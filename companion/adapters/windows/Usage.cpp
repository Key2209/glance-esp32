#include "Usage.h"
#include <windows.h>

namespace glance {

static std::uint64_t ticks(FILETIME value)
{
    return (std::uint64_t(value.dwHighDateTime) << 32) | value.dwLowDateTime;
}

std::optional<Metrics> Usage::sample()
{
    FILETIME idleTime, kernelTime, userTime;
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime) || !GlobalMemoryStatusEx(&memory))
        return std::nullopt;
    const auto total = ticks(kernelTime) + ticks(userTime);
    const auto idle = ticks(idleTime);
    const auto interval = total - lastTotal_;
    const auto inactive = idle - lastIdle_;
    const bool valid = lastTotal_ && total > lastTotal_ && inactive <= interval;
    lastIdle_ = idle;
    lastTotal_ = total;
    if (!valid) return std::nullopt;
    const int cpu = static_cast<int>(((interval - inactive) * 100 + interval / 2) / interval);
    return Metrics{cpu, static_cast<int>(memory.dwMemoryLoad), std::chrono::system_clock::now()};
}

}
