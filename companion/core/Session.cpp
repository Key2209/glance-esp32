#include "Session.h"

namespace glance {

using namespace std::chrono_literals;

void Session::requestPairing(Time now)
{
    if (trusted_ || state_ != State::Offline)
        return;
    deadline_ = now + 30s;
    notice_ = Notice::None;
    state_ = State::AwaitingApproval;
}

int Session::secondsLeft(Time now) const
{
    if (state_ != State::AwaitingApproval || now >= deadline_)
        return 0;
    return static_cast<int>(std::chrono::ceil<std::chrono::seconds>(deadline_ - now).count());
}

void Session::expirePairing(Time now)
{
    if (state_ == State::AwaitingApproval && now >= deadline_) {
        state_ = State::Offline;
        notice_ = Notice::Expired;
    }
}

void Session::decidePairing(bool allow, Time now)
{
    expirePairing(now);
    if (state_ != State::AwaitingApproval)
        return;
    trusted_ = allow;
    state_ = allow ? State::Verifying : State::Offline;
    notice_ = allow ? Notice::None : Notice::Rejected;
}

void Session::reconnect()
{
    if (trusted_ && state_ == State::Offline) {
        notice_ = Notice::None;
        state_ = State::Verifying;
    }
}

void Session::verify()
{
    if (!trusted_ || state_ != State::Verifying)
        return;
    const bool valid = desktop_.verifySession();
    state_ = valid ? State::Online : State::Offline;
    notice_ = valid ? Notice::None : Notice::VerificationFailed;
}

void Session::disconnect()
{
    state_ = State::Offline;
    notice_ = Notice::None;
}

void Session::revoke()
{
    trusted_ = false;
    state_ = State::Offline;
    notice_ = Notice::Revoked;
}

Metrics Session::sample(Time now)
{
    metrics_ = desktop_.sample();
    lastSampleTime_ = now;
    return *metrics_;
}

bool Session::fresh(Time now) const
{
    return metrics_.has_value() && now - lastSampleTime_ <= 5s;
}

std::optional<Metrics> Session::sharedMetrics(Time now) const
{
    return authorized() && fresh(now) ? metrics_ : std::nullopt;
}

MediaResult Session::control(MediaCommand command)
{
    if (!authorized())
        return MediaResult::Unauthorized;
    return desktop_.execute(command);
}

}
