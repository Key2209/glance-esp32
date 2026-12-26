#include "MockDesktop.h"

#include <array>
#include <cmath>

namespace glance {

namespace {
struct Track {
    const char *title;
    const char *artist;
};

constexpr std::array<Track, 3> tracks{{
    {"Morning Tide", "Lumen Bay"},
    {"Through the Pines", "North Window"},
    {"Dusk in Blue", "Iris Lane"}
}};
}

Metrics MockDesktop::sample()
{
    const double step = sampleIndex_++;
    const int cpu = 32 + static_cast<int>(12 * std::sin(step * 0.51) + 7 * std::sin(step * 1.63));
    const int memory = 57 + static_cast<int>(5 * std::sin(step * 0.21) + 2 * std::cos(step * 0.72));
    return {cpu, memory, std::chrono::system_clock::now()};
}

std::optional<Playback> MockDesktop::playback() const
{
    if (!playerOpen)
        return std::nullopt;
    return Playback{tracks[track_].title, tracks[track_].artist, playing_};
}

MediaResult MockDesktop::execute(MediaCommand command)
{
    if (!playerOpen)
        return MediaResult::NoPlayer;
    switch (command) {
    case MediaCommand::Previous:
        track_ = track_ == 0 ? static_cast<unsigned>(tracks.size() - 1) : track_ - 1;
        break;
    case MediaCommand::TogglePlayback:
        playing_ = !playing_;
        break;
    case MediaCommand::Next:
        track_ = (track_ + 1) % tracks.size();
        break;
    default:
        return MediaResult::Unsupported;
    }
    return MediaResult::Success;
}

}
