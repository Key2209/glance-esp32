#include "adapters/mock/MockDesktop.h"
#include "core/Session.h"

#include <chrono>
#include <iostream>

// Keep the checks (including the simulated commands) active in Release builds.
#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main()
{
    using namespace std::chrono_literals;
    using glance::MediaCommand;
    using glance::MediaResult;
    using glance::MockDesktop;
    using glance::Session;

    MockDesktop desktop;
    Session session(desktop);
    const Session::Time start{};

    CHECK(!session.fresh(start));
    session.sample(start);
    CHECK(!session.sharedMetrics(start));
    CHECK(session.control(MediaCommand::TogglePlayback) == MediaResult::Unauthorized);
    session.requestPairing(start);
    CHECK(session.state() == Session::State::AwaitingApproval);
    CHECK(session.secondsLeft(start) == 30);
    session.decidePairing(false, start + 100ms);
    CHECK(session.notice() == Session::Notice::Rejected);
    session.decidePairing(true, start + 200ms);
    CHECK(!session.trusted());

    session.requestPairing(start + 300ms);
    session.decidePairing(true, start + 1s);
    CHECK(session.state() == Session::State::Verifying);
    CHECK(!session.sharedMetrics(start + 1s));
    CHECK(session.control(MediaCommand::Next) == MediaResult::Unauthorized);
    session.verify();
    CHECK(session.authorized());

    const auto sample = session.sample(start + 2s);
    const auto shared = session.sharedMetrics(start + 7s);
    CHECK(shared && shared->sampledAt == sample.sampledAt);
    CHECK(!session.sharedMetrics(start + 7s + 1ms));
    CHECK(session.control(MediaCommand::TogglePlayback) == MediaResult::Success);
    const auto initial = session.playback();
    CHECK(initial && initial->playing);
    CHECK(session.control(MediaCommand::Next) == MediaResult::Success);
    CHECK(session.playback() && session.playback()->title != initial->title);
    CHECK(session.control(MediaCommand::Previous) == MediaResult::Success);
    CHECK(session.playback() && session.playback()->title == initial->title);
    desktop.playerOpen = false;
    CHECK(session.control(MediaCommand::Next) == MediaResult::NoPlayer);
    CHECK(!session.playback());

    session.sample(start + 8s);
    session.disconnect();
    CHECK(session.trusted() && !session.authorized());
    CHECK(session.control(MediaCommand::Next) == MediaResult::Unauthorized);
    desktop.verificationAllowed = false;
    session.reconnect();
    session.verify();
    CHECK(session.notice() == Session::Notice::VerificationFailed);
    CHECK(!session.sharedMetrics(start + 9s));
    desktop.verificationAllowed = true;
    session.reconnect();
    session.verify();
    CHECK(session.authorized());

    session.disconnect();
    session.reconnect();
    session.revoke();
    session.verify();
    CHECK(!session.trusted() && !session.authorized());
    CHECK(!session.sharedMetrics(start + 10s));
    session.reconnect();
    CHECK(session.state() == Session::State::Offline);

    MockDesktop expiringDesktop;
    Session expiring(expiringDesktop);
    expiring.requestPairing(start);
    expiring.requestPairing(start + 20s);
    CHECK(expiring.secondsLeft(start + 29999ms) == 1);
    expiring.decidePairing(true, start + 30s);
    CHECK(expiring.state() == Session::State::Offline);
    CHECK(expiring.notice() == Session::Notice::Expired);
    expiring.requestPairing(start + 31s);
    expiring.expirePairing(start + 62s);
    CHECK(!expiring.trusted() && expiring.notice() == Session::Notice::Expired);
}
