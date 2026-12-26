#pragma once

#include <array>
#include <cstdint>

namespace glance {

int receiverKeyboardBattery(bool *detected = nullptr);

namespace aula {
using Report = std::array<std::uint8_t, 33>;
Report batteryRequest(bool fallback = false);
int batteryPercent(const Report &report, std::size_t length);
}

}
