#pragma once

#include "Desktop.h"

namespace glance {

class Session {
public:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    enum class State { Offline, AwaitingApproval, Verifying, Online };
    enum class Notice { None, Rejected, Expired, Revoked, VerificationFailed };

    explicit Session(Desktop &desktop) : desktop_(desktop) {}

    State state() const { return state_; }
    Notice notice() const { return notice_; }
    bool trusted() const { return trusted_; }
    bool authorized() const { return trusted_ && state_ == State::Online; }

    void requestPairing(Time now);
    int secondsLeft(Time now) const;
    void expirePairing(Time now);
    void decidePairing(bool allow, Time now);
    void reconnect();
    void verify();
    void disconnect();
    void revoke();

    Metrics sample(Time now);
    bool fresh(Time now) const;
    std::optional<Metrics> sharedMetrics(Time now) const;
    std::optional<Playback> playback() const { return desktop_.playback(); }
    MediaResult control(MediaCommand command);

private:
    Desktop &desktop_;
    State state_ = State::Offline;
    Notice notice_ = Notice::None;
    bool trusted_ = false;
    Time deadline_{};
    Time lastSampleTime_{};
    std::optional<Metrics> metrics_;
};

}
