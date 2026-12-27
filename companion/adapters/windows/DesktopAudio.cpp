#include "DesktopAudio.h"

#include <QFileInfo>
#include <QThread>
#include <algorithm>
#include <vector>
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

namespace glance {
namespace {

using Microsoft::WRL::ComPtr;

class Apartment {
public:
    ~Apartment() { if (SUCCEEDED(result_)) CoUninitialize(); }
    bool ready() const { return SUCCEEDED(result_) || result_ == RPC_E_CHANGED_MODE; }

private:
    const HRESULT result_ = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
};

struct Endpoint {
    ComPtr<IMMDevice> device;
    QString id;
    QString name;
};

QString deviceId(IMMDevice *device)
{
    LPWSTR id = nullptr;
    if (FAILED(device->GetId(&id))) return {};
    const QString result = QString::fromWCharArray(id);
    CoTaskMemFree(id);
    return result;
}

QString defaultId(IMMDeviceEnumerator *devices, ERole role)
{
    ComPtr<IMMDevice> device;
    if (FAILED(devices->GetDefaultAudioEndpoint(eRender, role, device.GetAddressOf()))) return {};
    return deviceId(device.Get());
}

QString deviceName(IMMDevice *device)
{
    constexpr PROPERTYKEY friendlyName = {
        {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
    ComPtr<IPropertyStore> properties;
    if (FAILED(device->OpenPropertyStore(STGM_READ, properties.GetAddressOf()))) return {};
    PROPVARIANT value{};
    QString name;
    if (SUCCEEDED(properties->GetValue(friendlyName, &value)) && value.vt == VT_LPWSTR)
        name = QString::fromWCharArray(value.pwszVal).simplified();
    PropVariantClear(&value);
    return name;
}

std::vector<Endpoint> renderDevices(IMMDeviceEnumerator *devices)
{
    ComPtr<IMMDeviceCollection> collection;
    UINT count = 0;
    std::vector<Endpoint> endpoints;
    if (FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, collection.GetAddressOf())) ||
        FAILED(collection->GetCount(&count))) return endpoints;
    for (UINT index = 0; index < count; ++index) {
        Endpoint endpoint;
        if (FAILED(collection->Item(index, endpoint.device.GetAddressOf()))) continue;
        endpoint.id = deviceId(endpoint.device.Get());
        endpoint.name = deviceName(endpoint.device.Get());
        endpoints.push_back(std::move(endpoint));
    }
    std::sort(endpoints.begin(), endpoints.end(), [](const auto &left, const auto &right) {
        return left.name == right.name ? left.id < right.id : left.name < right.name;
    });
    return endpoints;
}

QStringList describeOutputs(const std::vector<Endpoint> &endpoints, const QString &current,
                            DesktopAudioState &result)
{
    QStringList ids;
    for (const auto &endpoint : endpoints) {
        if (endpoint.id.isEmpty() || endpoint.name.isEmpty()) continue;
        if (ids.size() == 8) {
            if (endpoint.id != current) continue;
            result.outputs.removeLast();
            ids.removeLast();
        }
        QString name = endpoint.name;
        for (int number = 2; result.outputs.contains(name); ++number)
            name = endpoint.name + QStringLiteral(" (%1)").arg(number);
        result.outputs.append(name);
        ids.append(endpoint.id);
    }
    result.output = ids.indexOf(current);
    return ids;
}

QString processName(DWORD pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return {};
    wchar_t path[2048];
    DWORD length = 2048;
    QString name;
    if (QueryFullProcessImageNameW(process, 0, path, &length))
        name = QFileInfo(QString::fromWCharArray(path, int(length))).fileName().toLower();
    CloseHandle(process);
    return name;
}

using Group = int DesktopAudioState::*;

Group groupFor(const QString &name, const QStringList &games)
{
    static const QStringList browsers = {
        "chrome.exe", "msedge.exe", "firefox.exe", "brave.exe", "opera.exe",
        "vivaldi.exe", "360se.exe", "360chrome.exe", "qqbrowser.exe", "arc.exe", "zen.exe"};
    static const QStringList defaults = {
        "cs2.exe", "league of legends.exe", "valorant-win64-shipping.exe", "dota2.exe",
        "overwatch.exe", "tslgame.exe", "yuanshen.exe", "genshinimpact.exe", "starrail.exe"};
    if (name.isEmpty()) return nullptr;
    if (name == "qqmusic.exe") return &DesktopAudioState::music;
    if (browsers.contains(name)) return &DesktopAudioState::browser;
    if ((games.isEmpty() ? defaults : games).contains(name, Qt::CaseInsensitive))
        return &DesktopAudioState::game;
    return nullptr;
}

struct MixerSession {
    Group group;
    ComPtr<ISimpleAudioVolume> volume;
};

std::vector<MixerSession> findSessions(const std::vector<Endpoint> &endpoints, const QStringList &games)
{
    std::vector<MixerSession> matches;
    for (const auto &endpoint : endpoints) {
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> sessions;
        int count = 0;
        if (FAILED(endpoint.device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                             reinterpret_cast<void **>(manager.GetAddressOf()))) ||
            FAILED(manager->GetSessionEnumerator(sessions.GetAddressOf())) ||
            FAILED(sessions->GetCount(&count))) continue;
        for (int index = 0; index < count; ++index) {
            ComPtr<IAudioSessionControl> control;
            ComPtr<IAudioSessionControl2> info;
            AudioSessionState state;
            DWORD pid = 0;
            if (FAILED(sessions->GetSession(index, control.GetAddressOf())) ||
                FAILED(control->GetState(&state)) || state == AudioSessionStateExpired ||
                FAILED(control.As(&info)) || info->GetProcessId(&pid) != S_OK || !pid) continue;
            MixerSession match{groupFor(processName(pid), games), {}};
            if (match.group && SUCCEEDED(control.As(&match.volume))) matches.push_back(std::move(match));
        }
    }
    return matches;
}

int level(ISimpleAudioVolume *volume)
{
    float value = 0;
    return SUCCEEDED(volume->GetMasterVolume(&value)) ? qBound(0, qRound(value * 100), 100) : 101;
}

struct PolicyConfig : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR id, ERole role) = 0;
};

QString switchOutput(IMMDeviceEnumerator *devices, const QString &id)
{
    constexpr CLSID policyClient =
        {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
    constexpr IID policyInterface =
        {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}};
    ComPtr<PolicyConfig> policy;
    if (FAILED(CoCreateInstance(policyClient, nullptr, CLSCTX_ALL, policyInterface,
                                reinterpret_cast<void **>(policy.GetAddressOf()))))
        return QStringLiteral("UNSUPPORTED");
    const auto target = id.toStdWString();
    const auto previous = defaultId(devices, eMultimedia);
    for (const auto role : {eMultimedia, eConsole}) {
        if (defaultId(devices, role) != id && FAILED(policy->SetDefaultEndpoint(target.c_str(), role))) {
            if (role == eConsole && !previous.isEmpty() && previous != id && defaultId(devices, eMultimedia) == id)
                policy->SetDefaultEndpoint(previous.toStdWString().c_str(), eMultimedia);
            return QStringLiteral("FAILED");
        }
    }
    for (int attempt = 0; attempt < 6; ++attempt) {
        if (attempt) QThread::msleep(30);
        if (defaultId(devices, eMultimedia) == id && defaultId(devices, eConsole) == id)
            return QStringLiteral("OK");
    }
    return QStringLiteral("UNCONFIRMED");
}

ComPtr<IMMDeviceEnumerator> enumerator()
{
    ComPtr<IMMDeviceEnumerator> devices;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(devices.GetAddressOf()));
    return devices;
}

}

DesktopAudioState DesktopAudio::read(const QStringList &games)
{
    DesktopAudioState result;
    Apartment apartment;
    if (!apartment.ready()) return result;
    const auto devices = enumerator();
    if (!devices) return result;
    const auto endpoints = renderDevices(devices.Get());
    describeOutputs(endpoints, defaultId(devices.Get(), eMultimedia), result);
    for (const auto &session : findSessions(endpoints, games)) {
        const int value = level(session.volume.Get());
        int &groupLevel = result.*session.group;
        if (value <= 100 && (groupLevel == 101 || value > groupLevel)) groupLevel = value;
    }
    return result;
}

QString DesktopAudio::execute(const QString &verb, int value, const QStringList &games,
                              const QStringList &expectedOutputs)
{
    const bool output = verb == "OUTPUT";
    const Group group = verb == "MUSICVOL" ? &DesktopAudioState::music :
                        verb == "WEBVOL" ? &DesktopAudioState::browser :
                        verb == "GAMEVOL" ? &DesktopAudioState::game : nullptr;
    if ((!output && !group) || value < 0 || value > (output ? 7 : 100) ||
        (output && value >= expectedOutputs.size())) return QStringLiteral("UNSUPPORTED");
    Apartment apartment;
    if (!apartment.ready()) return QStringLiteral("UNSUPPORTED");
    const auto devices = enumerator();
    if (!devices) return QStringLiteral("UNSUPPORTED");
    const auto endpoints = renderDevices(devices.Get());
    if (output) {
        DesktopAudioState snapshot;
        const auto ids = describeOutputs(endpoints, defaultId(devices.Get(), eMultimedia), snapshot);
        if (snapshot.outputs != expectedOutputs) return QStringLiteral("UNCONFIRMED");
        return switchOutput(devices.Get(), ids.at(value));
    }

    bool changed = false, failed = false, confirmed = true;
    for (const auto &session : findSessions(endpoints, games)) {
        if (session.group != group) continue;
        if (FAILED(session.volume->SetMasterVolume(float(value) / 100, nullptr))) failed = true;
        else {
            changed = true;
            if (level(session.volume.Get()) != value) confirmed = false;
        }
    }
    if (!changed) return failed ? QStringLiteral("FAILED") : QStringLiteral("NO_PLAYER");
    return confirmed && !failed ? QStringLiteral("OK") : QStringLiteral("UNCONFIRMED");
}

}
