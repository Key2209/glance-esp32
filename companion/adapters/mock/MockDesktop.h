#pragma once

#include "core/Desktop.h"

namespace glance {

class MockDesktop final : public Desktop {
public:
    bool verifySession() const override { return verificationAllowed; }
    Metrics sample() override;
    std::optional<Playback> playback() const override;
    MediaResult execute(MediaCommand command) override;

    bool verificationAllowed = true;
    bool playerOpen = true;

private:
    unsigned sampleIndex_ = 0;
    unsigned track_ = 0;
    bool playing_ = false;
};

}
