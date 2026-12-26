#include "adapters/windows/RazerBattery.h"
#include <iostream>
#include <string_view>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    using namespace glance::razer;
    const auto request = batteryRequest();
    Report expected{0, 0, 0x1f, 0, 0, 0, 2, 7, 0x80};
    expected[89] = 0x85;
    CHECK(request == expected);
    CHECK(batteryPercent(request) == -1);
    auto response = request;
    response[1] = 0x04;
    CHECK(batteryPercent(response) == -1);
    response[1] = 0x02;
    CHECK(batteryPercent(response) == 0);
    response[10] = 128;
    response[89] = 0x05;
    CHECK(batteryPercent(response) == 50);
    response[10] = 255;
    response[89] = 0x7a;
    CHECK(batteryPercent(response) == 100);
    for (int index : {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 89}) {
        auto invalid = response;
        invalid[index] ^= 1;
        CHECK(batteryPercent(invalid) == -1);
    }
    if (argc == 2 && std::string_view(argv[1]) == "--live")
        std::cout << "DeathAdder V3 Pro battery=" << glance::razerMouseBattery() << '\n';
    return 0;
}
