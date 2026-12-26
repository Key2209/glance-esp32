#include "adapters/windows/PeripheralBattery.h"
#include <cstdio>

using namespace glance;

int main(int argc, char **argv)
{
    if (argc == 2 && QByteArray(argv[1]) == "--live") {
        const auto sample = PeripheralBattery::read();
        std::printf("mouse=%d keyboard=%d mouseIdentified=%d keyboardIdentified=%d\n",
                    sample.mouse.percent, sample.keyboard.percent, !sample.mouse.name.isEmpty(), !sample.keyboard.name.isEmpty());
        return 0;
    }
    PeripheralBattery sample;
    const QByteArray prefix = "deadbeef 27";
    sample.considerBluetooth(false, true, false, {96, "Mi Mouse3C"});
    sample.considerBluetooth(true, false, false, {84, "Headphones"});
    sample.considerBluetooth(true, true, true, {49, "Composite"});
    sample.considerBluetooth(true, true, false, {255, "Mouse"});
    if (sample.frame(prefix) != "GL1 BAT deadbeef 27 101 101\n") return 1;
    sample.considerBluetooth(true, false, true, {0, "Keyboard"});
    sample.considerBluetooth(true, true, true, {100, "Mi Mouse3C"});
    sample.considerBluetooth(true, true, false, {50, "Second mouse"});
    if (sample.frame(prefix) != "GL1 BAT deadbeef 27 100 0\n") return 2;
    sample.keyboard = {36, "Receiver"};
    sample.considerBluetooth(true, true, true, {80, "Keyboard"});
    if (sample.keyboard.name != "Receiver" || sample.keyboard.percent != 36) return 3;
    return 0;
}
