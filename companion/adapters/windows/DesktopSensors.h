#pragma once

#include <QtGlobal>
#include <chrono>
#include <map>

namespace glance {

struct SensorState {
    qint64 down = -1;
    qint64 up = -1;
    int gpu = -1;
    int fan = -1;
};

class NetworkRates {
public:
    struct Counters { quint64 received, sent; };
    using Interfaces = std::map<quint64, Counters>;
    using Clock = std::chrono::steady_clock;

    SensorState update(Interfaces current, Clock::time_point now);

private:
    Interfaces previous_;
    Clock::time_point sampledAt_{};
};

class DesktopSensors {
public:
    SensorState sample();

private:
    NetworkRates network_;
    NetworkRates::Clock::time_point retryFanAt_{};
};

}
