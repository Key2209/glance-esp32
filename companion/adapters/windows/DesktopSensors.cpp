#include "DesktopSensors.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <wbemidl.h>
#include <wrl/client.h>
#include <QLibrary>
#include <cmath>
#include <limits>
#include <memory>

namespace glance {
namespace {

NetworkRates::Interfaces networkCounters()
{
    NetworkRates::Interfaces counters;
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR) return {};
    for (ULONG index = 0; index < table->NumEntries; ++index) {
        const auto &row = table->Table[index];
        const auto flags = row.InterfaceAndOperStatusFlags;
        if (row.OperStatus != IfOperStatusUp || !flags.HardwareInterface || flags.FilterInterface ||
            row.Type == IF_TYPE_SOFTWARE_LOOPBACK || row.Type == IF_TYPE_TUNNEL) continue;
        counters[row.InterfaceLuid.Value] = {row.InOctets, row.OutOctets};
    }
    FreeMibTable(table);
    return counters;
}

namespace wddm {

struct Adapter { UINT handle; LUID luid; ULONG sources; BOOL precise; };
struct Enumeration { ULONG count; Adapter *items; };
struct Query { UINT handle, kind; void *data; UINT size; };
struct Performance {
    UINT index;
    alignas(8) UINT64 memoryHz, maxMemoryHz, overclockHz, bandwidth, pcie;
    ULONG fanRpm, power, temperatureTenths;
    UCHAR powerOverride;
};
struct Limits {
    UINT index;
    alignas(8) UINT64 bandwidth, pcie;
    ULONG maxFanRpm, maxTemperature, warningTemperature;
};
static_assert(sizeof(Adapter) == 20 && sizeof(Performance) == 64 && sizeof(Limits) == 40);

extern "C" LONG APIENTRY D3DKMTEnumAdapters2(Enumeration *);
extern "C" LONG APIENTRY D3DKMTQueryAdapterInfo(const Query *);
extern "C" LONG APIENTRY D3DKMTCloseAdapter(const UINT *);

template<class Data>
bool read(UINT handle, UINT kind, Data &data)
{
    const Query query{handle, kind, &data, sizeof data};
    return D3DKMTQueryAdapterInfo(&query) >= 0;
}

void sample(SensorState &state)
{
    constexpr UINT adapterType = 15, performance = 62, limits = 63;
    constexpr UINT render = 1, software = 4, discrete = 16, integrated = 32, indirect = 64;
    Adapter adapters[32]{};
    Enumeration enumeration{32, adapters};
    if (D3DKMTEnumAdapters2(&enumeration) < 0) return;

    int best = -1;
    for (ULONG index = 0; index < enumeration.count; ++index) {
        const auto handle = adapters[index].handle;
        UINT type = 0;
        if (read(handle, adapterType, type) && (type & render) && !(type & (software | indirect))) {
            const int priority = (type & discrete) ? 2 : (type & integrated) ? 0 : 1;
            Performance data{};
            if (priority > best && read(handle, performance, data)) {
                best = priority;
                state.gpu = data.temperatureTenths > 0 && data.temperatureTenths <= 1500
                    ? int((data.temperatureTenths + 5) / 10) : -1;
                Limits caps{};
                const bool fanPresent = data.fanRpm || (read(handle, limits, caps) && caps.maxFanRpm);
                state.fan = fanPresent && data.fanRpm <= 30000 ? int(data.fanRpm) : -1;
            }
        }
        D3DKMTCloseAdapter(&handle);
    }
}

}

using Microsoft::WRL::ComPtr;

class NvidiaTemperature {
public:
    NvidiaTemperature()
    {
        wchar_t directory[MAX_PATH];
        const auto length = GetSystemDirectoryW(directory, MAX_PATH);
        if (!length || length >= MAX_PATH) return;
        library_.setFileName(QString::fromWCharArray(directory) + "/nvml.dll");
        const auto initialize = reinterpret_cast<int (*)()>(library_.resolve("nvmlInit_v2"));
        shutdown_ = reinterpret_cast<int (*)()>(library_.resolve("nvmlShutdown"));
        device_ = reinterpret_cast<int (*)(unsigned, void **)>(library_.resolve("nvmlDeviceGetHandleByIndex_v2"));
        temperature_ = reinterpret_cast<int (*)(void *, unsigned, unsigned *)>(library_.resolve("nvmlDeviceGetTemperature"));
        ready_ = initialize && shutdown_ && device_ && temperature_ && initialize() == 0;
    }

    ~NvidiaTemperature() { if (ready_) shutdown_(); }

    int read() const
    {
        void *handle = nullptr;
        unsigned degrees = 0;
        if (ready_ && device_(0, &handle) == 0 && temperature_(handle, 0, &degrees) == 0 &&
            degrees > 0 && degrees <= 150) return int(degrees);
        return -1;
    }

private:
    QLibrary library_;
    bool ready_ = false;
    int (*shutdown_)() = nullptr;
    int (*device_)(unsigned, void **) = nullptr;
    int (*temperature_)(void *, unsigned, unsigned *) = nullptr;
};

struct Apartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Apartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

struct Property : VARIANT {
    Property() { VariantInit(this); }
    ~Property() { VariantClear(this); }
};

auto bstr(const wchar_t *text)
{
    return std::unique_ptr<OLECHAR, decltype(&SysFreeString)>(SysAllocString(text), SysFreeString);
}

int asusGpuFan()
{
    Apartment com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) return -1;
    ComPtr<IWbemLocator> locator;
    ComPtr<IWbemServices> services;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_IWbemLocator,
                                reinterpret_cast<void **>(locator.GetAddressOf()))) ||
        FAILED(locator->ConnectServer(bstr(L"ROOT\\WMI").get(), nullptr, nullptr, nullptr,
                                      WBEM_FLAG_CONNECT_USE_MAX_WAIT, nullptr, nullptr, &services)) ||
        FAILED(CoSetProxyBlanket(services.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                 RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE)))
        return -1;

    const auto provider = bstr(L"AsusAtkWmi_WMNB");
    ComPtr<IWbemClassObject> deviceClass, signature, input, instance, output;
    ComPtr<IEnumWbemClassObject> instances;
    ULONG count = 0;
    Property path, deviceId, status;
    deviceId.vt = VT_I4;
    deviceId.lVal = 0x00110014;
    if (FAILED(services->GetObject(provider.get(), 0, nullptr, &deviceClass, nullptr)) ||
        FAILED(deviceClass->GetMethod(L"DSTS", 0, &signature, nullptr)) || !signature ||
        FAILED(signature->SpawnInstance(0, &input)) ||
        FAILED(input->Put(L"Device_ID", 0, &deviceId, 0)) ||
        FAILED(services->CreateInstanceEnum(provider.get(), WBEM_FLAG_FORWARD_ONLY |
                                            WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &instances)) ||
        instances->Next(250, 1, &instance, &count) != S_OK || count != 1 ||
        FAILED(instance->Get(L"__RELPATH", 0, &path, nullptr, nullptr)) || path.vt != VT_BSTR ||
        FAILED(services->ExecMethod(path.bstrVal, bstr(L"DSTS").get(), 0, nullptr, input.Get(),
                                    &output, nullptr)) || !output ||
        FAILED(output->Get(L"device_status", 0, &status, nullptr, nullptr)) || status.vt != VT_I4)
        return -1;
    const int hundreds = status.lVal & 0xffff;
    return (status.lVal & 0x10000) && hundreds <= 200 ? hundreds * 100 : -1;
}

}

SensorState NetworkRates::update(Interfaces current, Clock::time_point now)
{
    SensorState state;
    const auto elapsed = std::chrono::duration<double>(now - sampledAt_).count();
    if (elapsed > 0 && elapsed <= 5) {
        double received = 0, sent = 0;
        bool matched = false;
        for (const auto &[id, bytes] : current) {
            const auto prev = previous_.find(id);
            if (prev == previous_.end() || bytes.received < prev->second.received ||
                bytes.sent < prev->second.sent) continue;
            received += double(bytes.received - prev->second.received);
            sent += double(bytes.sent - prev->second.sent);
            matched = true;
        }
        if (matched && received / elapsed < double(std::numeric_limits<qint64>::max()) &&
            sent / elapsed < double(std::numeric_limits<qint64>::max())) {
            state.down = std::llround(received / elapsed);
            state.up = std::llround(sent / elapsed);
        }
    }
    previous_ = std::move(current);
    sampledAt_ = now;
    return state;
}

SensorState DesktopSensors::sample()
{
    const auto now = NetworkRates::Clock::now();
    auto state = network_.update(networkCounters(), now);
    wddm::sample(state);
    if (state.gpu < 0) {
        static const NvidiaTemperature nvidia;
        state.gpu = nvidia.read();
    }
    if (state.fan < 0 && now >= retryFanAt_) {
        state.fan = asusGpuFan();
        if (state.fan < 0) retryFanAt_ = now + std::chrono::seconds(30);
    }
    return state;
}

}
