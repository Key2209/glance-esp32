#include "DisplayBrightness.h"

#include <QFileInfo>
#include <QMutex>
#include <QProcess>
#include <QRegularExpression>
#include <QThread>
#include <vector>
#include <windows.h>
#include <lowlevelmonitorconfigurationapi.h>

namespace glance {
namespace {

constexpr BYTE brightnessCode = 0x10;
QMutex displayMutex;

struct Target {
    QString source;
    QString name;
    QString id;
    QString twinkleExe;
    QString twinkleId;
    HMONITOR monitor = nullptr;
};

bool external(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY type)
{
    return type == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL ||
           type == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI ||
           type == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DVI ||
           type == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HD15 ||
           type == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EXTERNAL;
}

BOOL CALLBACK locateMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
    auto &target = *reinterpret_cast<Target *>(data);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info) && QString::fromWCharArray(info.szDevice) == target.source)
        target.monitor = monitor;
    return TRUE;
}

Target identify()
{
    const QString exe = qEnvironmentVariable("GLANCE_TWINKLE_EXE").trimmed();
    const QString id = qEnvironmentVariable("GLANCE_TWINKLE_ID").trimmed().toUpper();
    if (!exe.isEmpty() || !id.isEmpty()) {
        const QFileInfo file(exe);
        if (!file.isAbsolute() || !file.isFile() || file.suffix().compare("exe", Qt::CaseInsensitive) ||
            !QRegularExpression("^UID[0-9]+$").match(id).hasMatch()) return {};
    }

    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS)
        return {};
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount,
                           modes.data(), nullptr) != ERROR_SUCCESS) return {};

    Target selected;
    QStringList sources;
    int matches = 0;
    for (UINT32 index = 0; index < pathCount; ++index) {
        const auto &path = paths[index];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source),
                         path.sourceInfo.adapterId, path.sourceInfo.id};
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target),
                         path.targetInfo.adapterId, path.targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS ||
            DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) return {};
        const QString gdiName = QString::fromWCharArray(source.viewGdiDeviceName);
        const QString devicePath = QString::fromWCharArray(target.monitorDevicePath).toUpper();
        sources.append(gdiName);
        if (!id.isEmpty()) {
            if (!devicePath.contains(id)) continue;
            if (!devicePath.contains("&" + id + "#")) return {};
        } else if (!external(path.targetInfo.outputTechnology)) {
            continue;
        }
        if (!external(path.targetInfo.outputTechnology) || devicePath.isEmpty()) return {};
        ++matches;
        selected = {gdiName, QString::fromWCharArray(target.monitorFriendlyDeviceName),
                    devicePath, exe, id};
    }
    if (matches != 1 || sources.count(selected.source) != 1) return {};
    EnumDisplayMonitors(nullptr, nullptr, locateMonitor, reinterpret_cast<LPARAM>(&selected));
    return selected;
}

class PhysicalMonitor {
public:
    explicit PhysicalMonitor(HMONITOR monitor)
    {
        DWORD count = 0;
        if (monitor && GetNumberOfPhysicalMonitorsFromHMONITOR(monitor, &count) && count == 1 &&
            GetPhysicalMonitorsFromHMONITOR(monitor, 1, &physical_)) valid_ = true;
    }

    ~PhysicalMonitor()
    {
        if (valid_) DestroyPhysicalMonitor(physical_.hPhysicalMonitor);
    }

    bool sample()
    {
        return valid_ && GetVCPFeatureAndVCPFeatureReply(physical_.hPhysicalMonitor, brightnessCode,
                                                        nullptr, &current, &maximum) &&
               maximum > 0 && maximum <= 65535 && current <= maximum;
    }

    bool set(DWORD value)
    {
        return valid_ && SetVCPFeature(physical_.hPhysicalMonitor, brightnessCode, value);
    }

    DWORD current = 0;
    DWORD maximum = 0;

private:
    PHYSICAL_MONITOR physical_{};
    bool valid_ = false;
};

}

DisplayState DisplayBrightness::read()
{
    QMutexLocker lock(&displayMutex);
    const auto target = identify();
    PhysicalMonitor monitor(target.monitor);
    if (!monitor.sample()) return {};
    return {qRound(100.0 * monitor.current / monitor.maximum), target.name, target.id};
}

QString DisplayBrightness::execute(int value, const DisplayState &expected)
{
    if (value < 0 || value > 100 || expected.id.isEmpty() ||
        expected.brightness < 0 || expected.brightness > 100) return QStringLiteral("UNSUPPORTED");
    QMutexLocker lock(&displayMutex);
    const auto target = identify();
    if (target.id != expected.id || target.name != expected.name) return QStringLiteral("UNCONFIRMED");
    PhysicalMonitor monitor(target.monitor);
    if (!monitor.sample()) return QStringLiteral("UNSUPPORTED");
    const auto raw = DWORD(qRound(value * monitor.maximum / 100.0));
    if (monitor.current == raw) return QStringLiteral("OK");
    const bool twinkle = !target.twinkleExe.isEmpty();
    if (twinkle) {
        if (!QProcess::startDetached(target.twinkleExe,
                                     {"--MonitorID=" + target.twinkleId, "--Set=" + QString::number(value)}))
            return QStringLiteral("FAILED");
    } else if (!monitor.set(raw)) {
        return QStringLiteral("FAILED");
    }
    for (int attempt = 0; attempt < (twinkle ? 8 : 3); ++attempt) {
        QThread::msleep(twinkle ? 120 : 60);
        if (monitor.sample() && monitor.current == raw) return QStringLiteral("OK");
    }
    return QStringLiteral("UNCONFIRMED");
}

}
