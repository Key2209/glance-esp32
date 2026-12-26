#include "adapters/windows/KeyboardBattery.h"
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
    using namespace glance::aula;
    const Report expected{0, 0xaa, 0x10, 0x18};
    const Report fallback{0, 0xaa, 0x10};
    CHECK(batteryRequest() == expected);
    CHECK(batteryRequest(true) == fallback);
    CHECK(batteryPercent(expected, expected.size()) == -1);
    CHECK(batteryPercent({}, 0) == -1);
    CHECK(batteryPercent({}, 33) == -1);
    for (std::size_t start : {0, 1}) {
        Report reply{};
        reply[start] = 0x55;
        reply[start + 1] = 0x10;
        reply[start + 2] = 0x18;
        reply[start + 26] = 1;
        for (int percent : {0, 1, 55, 100, 101, 255}) {
            reply[start + 25] = std::uint8_t(percent);
            CHECK(batteryPercent(reply, 32 + start) == (percent >= 1 && percent <= 100 ? percent : -1));
        }
        reply[start + 25] = 89;
        reply[start + 4] = 7;
        CHECK(batteryPercent(reply, start + 32) == 89);
        CHECK(batteryPercent(reply, start + 31) == -1);
        CHECK(batteryPercent(reply, 34) == -1);
        reply[start + 2] = 0;
        CHECK(batteryPercent(reply, start + 32) == 89);
        reply[start + 2] = 0x38;
        CHECK(batteryPercent(reply, start + 32) == -1);
        reply[start + 2] = 0x18;
        reply[start + 3] = 0x18;
        CHECK(batteryPercent(reply, start + 32) == -1);
        reply[start + 3] = 0;
        reply[start + 1] = 0xa0;
        CHECK(batteryPercent(reply, 32 + start) == -1);
        reply[start + 1] = 0x10;
        reply[start] = 0xaa;
        CHECK(batteryPercent(reply, 32 + start) == -1);
    }
    if (argc == 2 && std::string_view(argv[1]) == "--live")
        std::cout << "AULA F87ProV2C battery=" << glance::receiverKeyboardBattery() << '\n';
    return 0;
}
