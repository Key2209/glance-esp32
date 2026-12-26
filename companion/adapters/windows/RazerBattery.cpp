#include "RazerBattery.h"

#include <windows.h>
#include <setupapi.h>
extern "C" {
#include <hidsdi.h>
}
#include <vector>

namespace glance {
namespace {

std::uint8_t checksum(const razer::Report &report)
{
    std::uint8_t value = 0;
    for (std::size_t index = 3; index < 89; ++index) value ^= report[index];
    return value;
}

bool deathAdderV3Pro(HANDLE handle)
{
    HIDD_ATTRIBUTES attributes{};
    attributes.Size = sizeof attributes;
    if (!HidD_GetAttributes(handle, &attributes) || attributes.VendorID != 0x1532) return false;
    switch (attributes.ProductID) {
    case 0x00b6: case 0x00b7: case 0x00c2: case 0x00c3: break;
    default: return false;
    }
    PHIDP_PREPARSED_DATA parsed = nullptr;
    if (!HidD_GetPreparsedData(handle, &parsed)) return false;
    HIDP_CAPS caps{};
    const auto status = HidP_GetCaps(parsed, &caps);
    HidD_FreePreparsedData(parsed);
    return status == HIDP_STATUS_SUCCESS && caps.UsagePage == 1 && caps.Usage == 2 &&
           caps.FeatureReportByteLength == razer::Report{}.size();
}

int query(HANDLE handle)
{
    auto request = razer::batteryRequest();
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (!HidD_SetFeature(handle, request.data(), DWORD(request.size()))) return -1;
        Sleep(31);
        razer::Report response{};
        if (!HidD_GetFeature(handle, response.data(), DWORD(response.size()))) return -1;
        if (response[1] != 0x01 && response[1] != 0x04) return razer::batteryPercent(response);
    }
    return -1;
}

}

razer::Report razer::batteryRequest()
{
    Report report{};
    report[2] = 0x1f;
    report[6] = 0x02;
    report[7] = 0x07;
    report[8] = 0x80;
    report[89] = checksum(report);
    return report;
}

int razer::batteryPercent(const Report &report)
{
    if (report[0] || report[1] != 0x02 || report[2] != 0x1f || report[3] || report[4] ||
        report[5] || report[6] != 2 || report[7] != 7 || report[8] != 0x80 ||
        report[89] != checksum(report)) return -1;
    return (report[10] * 100 + 127) / 255;
}

int razerMouseBattery(bool *detected)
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
        std::vector<BYTE> storage(size);
        auto detail = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(storage.data());
        detail->cbSize = sizeof *detail;
        if (!SetupDiGetDeviceInterfaceDetailW(devices, &entry, detail, size, nullptr, nullptr)) continue;
        constexpr wchar_t prefix[] = L"\\\\?\\hid#vid_1532&pid_";
        if (_wcsnicmp(detail->DevicePath, prefix, std::size(prefix) - 1)) continue;
        HANDLE device = CreateFileW(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_EXISTING, 0, nullptr);
        if (device == INVALID_HANDLE_VALUE) continue;
        if (deathAdderV3Pro(device)) {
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
