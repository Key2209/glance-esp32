#include "KeyboardBattery.h"

#include <windows.h>
#include <setupapi.h>
extern "C" {
#include <hidsdi.h>
}
#include <cwchar>
#include <vector>

namespace glance {
namespace {

bool isAulaReceiver(HANDLE device)
{
    HIDD_ATTRIBUTES attributes{};
    attributes.Size = sizeof attributes;
    wchar_t product[128]{};
    if (!HidD_GetAttributes(device, &attributes) || attributes.VendorID != 0x0c45 ||
        attributes.ProductID != 0xfefc || !HidD_GetProductString(device, product, sizeof product) ||
        _wcsicmp(product, L"AULA F87ProV2C Dongle") != 0) return false;
    PHIDP_PREPARSED_DATA data = nullptr;
    if (!HidD_GetPreparsedData(device, &data)) return false;
    HIDP_CAPS caps{};
    const auto status = HidP_GetCaps(data, &caps);
    HidD_FreePreparsedData(data);
    return status == HIDP_STATUS_SUCCESS && caps.UsagePage == 0xff80 && caps.Usage == 1 &&
           caps.InputReportByteLength == aula::Report{}.size() &&
           caps.OutputReportByteLength == aula::Report{}.size();
}

DWORD transfer(HANDLE device, aula::Report &report, bool reading, DWORD timeoutMs)
{
    OVERLAPPED operation{};
    operation.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!operation.hEvent) return 0;
    DWORD count = 0;
    const auto size = DWORD(report.size());
    BOOL done = reading ? ReadFile(device, report.data(), size, &count, &operation)
                        : WriteFile(device, report.data(), size, &count, &operation);
    if (!done && GetLastError() == ERROR_IO_PENDING) {
        if (WaitForSingleObject(operation.hEvent, timeoutMs) == WAIT_OBJECT_0) {
            done = GetOverlappedResult(device, &operation, &count, FALSE);
        } else {
            CancelIoEx(device, &operation);
            GetOverlappedResult(device, &operation, &count, TRUE);
        }
    }
    CloseHandle(operation.hEvent);
    return done ? count : 0;
}

int query(HANDLE device)
{
    for (const bool fallback : {false, true}) {
        auto request = aula::batteryRequest(fallback);
        if (transfer(device, request, false, 150) != request.size()) break;
        const auto deadline = GetTickCount64() + 600;
        for (int read = 0; read < 8; ++read) {
            const auto now = GetTickCount64();
            if (now >= deadline) break;
            aula::Report response{};
            const auto length = transfer(device, response, true, DWORD(deadline - now));
            if (!length) break;
            const int level = aula::batteryPercent(response, length);
            if (level >= 0) return level;
        }
    }
    return -1;
}

}

aula::Report aula::batteryRequest(bool fallback)
{
    return {0, 0xaa, 0x10, std::uint8_t(fallback ? 0 : 0x18)};
}

int aula::batteryPercent(const Report &report, std::size_t length)
{
    const std::size_t start = report[0] == 0 ? 1 : 0;
    if (length != start + 32 || report[start] != 0x55 || report[start + 1] != 0x10 ||
        (report[start + 2] != 0x18 && report[start + 2] != 0) || report[start + 3] != 0) return -1;
    const int level = report[start + 25];
    return level >= 1 && level <= 100 ? level : -1;
}

int receiverKeyboardBattery(bool *detected)
{
    if (detected) *detected = false;
    GUID hid{};
    HidD_GetHidGuid(&hid);
    auto devices = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devices == INVALID_HANDLE_VALUE) return -1;
    SP_DEVICE_INTERFACE_DATA entry{};
    entry.cbSize = sizeof entry;
    int level = -1;
    for (DWORD index = 0; SetupDiEnumDeviceInterfaces(devices, nullptr, &hid, index, &entry); ++index) {
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(devices, &entry, nullptr, 0, &size, nullptr);
        if (size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        std::vector<BYTE> buffer(size);
        auto detail = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(buffer.data());
        detail->cbSize = sizeof *detail;
        if (!SetupDiGetDeviceInterfaceDetailW(devices, &entry, detail, size, nullptr, nullptr)) continue;
        constexpr wchar_t first[] = L"\\\\?\\hid#vid_0c45&pid_fefc&mi_02#";
        constexpr wchar_t second[] = L"\\\\?\\hid#vid_0c45&pid_fefc&mi_03#";
        if (_wcsnicmp(detail->DevicePath, first, std::size(first) - 1) &&
            _wcsnicmp(detail->DevicePath, second, std::size(second) - 1)) continue;
        HANDLE device = CreateFileW(detail->DevicePath, GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OVERLAPPED, nullptr);
        if (device == INVALID_HANDLE_VALUE) continue;
        if (isAulaReceiver(device)) {
            if (detected) *detected = true;
            level = query(device);
        }
        CloseHandle(device);
        if (level >= 0) break;
    }
    SetupDiDestroyDeviceInfoList(devices);
    return level;
}

}
