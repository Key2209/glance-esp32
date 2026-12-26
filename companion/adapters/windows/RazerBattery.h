#pragma once

#include <array>
#include <cstdint>

namespace glance {

int razerMouseBattery(bool *detected = nullptr);

namespace razer {
using Report = std::array<std::uint8_t, 91>;
Report batteryRequest();
int batteryPercent(const Report &report);
}

}
