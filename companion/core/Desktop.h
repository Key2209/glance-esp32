#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace glance {

struct Metrics {
    int cpuPercent;
    int memoryPercent;
    std::chrono::system_clock::time_point sampledAt;
};

struct Playback {
    std::string title;
    std::string artist;
    bool playing;
};

enum class MediaCommand { Previous, TogglePlayback, Next };
enum class MediaResult { Success, Unauthorized, NoPlayer, Unsupported, Failed };

class Desktop {
public:
    virtual ~Desktop() = default;
    virtual bool verifySession() const = 0;
    virtual Metrics sample() = 0;
    virtual std::optional<Playback> playback() const = 0;
    virtual MediaResult execute(MediaCommand command) = 0;
};

}
