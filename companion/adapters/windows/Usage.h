#pragma once

#include "core/Desktop.h"
#include <cstdint>

namespace glance {

class Usage {
public:
    std::optional<Metrics> sample();

private:
    std::uint64_t lastTotal_ = 0;
    std::uint64_t lastIdle_ = 0;
};

}
