#include "adapters/windows/DesktopSensors.h"

#include <iostream>
#include <string_view>
#include <thread>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    using namespace std::chrono_literals;
    using glance::NetworkRates;
    NetworkRates rates;
    const auto start = NetworkRates::Clock::time_point{};
    auto state = rates.update({{1, {4000, 1000}}, {2, {3000, 5000}}}, start);
    CHECK(state.down == -1 && state.up == -1 && state.gpu == -1 && state.fan == -1);
    state = rates.update({{1, {4300, 1070}}, {2, {3001, 5200}}}, start + 500ms);
    CHECK(state.down == 602 && state.up == 540);
    state = rates.update({{1, {1, 2}}, {2, {3001, 5200}}, {3, {99999, 88888}}}, start + 1500ms);
    CHECK(state.down == 0 && state.up == 0);
    state = rates.update({{1, {901, 302}}}, start + 3000ms);
    CHECK(state.down == 600 && state.up == 200);
    state = rates.update({{1, {0, 0}}}, start + 4s);
    CHECK(state.down == -1 && state.up == -1);
    state = rates.update({{1, {99, 99}}}, start + 12s);
    CHECK(state.down == -1 && state.up == -1);
    state = rates.update({}, start + 13s);
    CHECK(state.down == -1 && state.up == -1);
    state = rates.update({{1, {999, 999}}}, start + 14s);
    CHECK(state.down == -1 && state.up == -1);
    if (argc == 2 && std::string_view(argv[1]) == "--live") {
        glance::DesktopSensors sensors;
        for (int index = 0; index < 3; ++index) {
            if (index) std::this_thread::sleep_for(1s);
            const auto before = NetworkRates::Clock::now();
            state = sensors.sample();
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(NetworkRates::Clock::now() - before);
            std::cout << "down=" << state.down << " up=" << state.up << " gpu=" << state.gpu
                      << " fan=" << state.fan << " sampled_in_ms=" << ms.count() << '\n';
        }
    }
    return 0;
}
