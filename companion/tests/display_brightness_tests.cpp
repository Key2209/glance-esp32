#include "adapters/windows/DisplayBrightness.h"

#include <iostream>
#include <string_view>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main(int argc, char **argv)
{
    using glance::DisplayBrightness;
    CHECK(DisplayBrightness::execute(0, {}) == "UNSUPPORTED");
    const auto state = DisplayBrightness::read();
    CHECK(state.brightness >= 0 && state.brightness <= 101);
    CHECK((state.brightness == 101) == state.id.isEmpty());
    CHECK(DisplayBrightness::execute(-1, state) == "UNSUPPORTED");
    CHECK(DisplayBrightness::execute(101, state) == "UNSUPPORTED");
    const glance::DisplayState stale{50, "old", "disconnected"};
    CHECK(DisplayBrightness::execute(0, stale) == "UNCONFIRMED");
    std::cout << "Display " << state.name.toStdString() << " brightness " << state.brightness << '\n';
    if (argc == 2 && std::string_view(argv[1]) == "--verify-write") {
        CHECK(state.brightness <= 100);
        const int target = state.brightness == 100 ? 99 : state.brightness + 1;
        const auto changed = DisplayBrightness::execute(target, state);
        const auto observed = DisplayBrightness::read();
        const auto restored = DisplayBrightness::execute(state.brightness, state);
        const auto finalState = DisplayBrightness::read();
        std::cout << "Observed " << observed.brightness << " restored " << finalState.brightness << '\n';
        CHECK(restored == "OK" && finalState.brightness == state.brightness);
        CHECK(changed == "OK" && observed.brightness == target);
    }
    qputenv("GLANCE_TWINKLE_ID", "UID");
    CHECK(DisplayBrightness::read().brightness == 101);
    CHECK(DisplayBrightness::execute(50, stale) == "UNCONFIRMED");
    return 0;
}
