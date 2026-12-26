#include "adapters/windows/MusicPulse.h"

#include <iostream>
#include <limits>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main()
{
    using glance::PeakDetector;
    const QVector<quint16> cues{0, 120, 275, 510, 700, 1090};
    CHECK(!glance::lyricAccent({}, 0, 600));
    CHECK(!glance::lyricAccent(cues, -1, 1500));
    CHECK(glance::lyricAccent(cues, 20, 1500) > glance::lyricAccent(cues, 510, 1500));
    CHECK(!glance::lyricAccent(cues, 100, 1500));
    CHECK(!glance::lyricAccent(cues, 120, 1500));
    CHECK(glance::lyricAccent(cues, 525, 1500) > 0);
    CHECK(glance::lyricAccent(cues, 1120, 1500) > 0);
    CHECK(!glance::lyricAccent(cues, 1500, 1500));
    PeakDetector steady;
    for (int time = 0; time < 1000; time += 20) CHECK(!steady.sample(0.f, time));
    CHECK(!steady.sample(std::numeric_limits<float>::quiet_NaN(), 1000));
    CHECK(!steady.sample(-1.f, 1020));
    CHECK(!steady.sample(1.1f, 1040));
    CHECK(steady.sample(0.6f, 1100) > 0);
    for (int time = 1120; time < 4000; time += 20) CHECK(!steady.sample(0.6f, time));
    PeakDetector constant;
    for (int time = 0; time < 4000; time += 20) CHECK(!constant.sample(.7f, time));
    for (float floor : {.02f, .2f, .4f}) {
        PeakDetector beats;
        int count = 0, previous = -201;
        for (int time = 0; time < 4000; time += 20) {
            const int strength = beats.sample(time % 400 == 200 ? 2.f * floor : floor, time);
            if (!strength) continue;
            CHECK(time - previous >= 201 && strength <= 255 && strength > 0);
            previous = time;
            ++count;
        }
        CHECK(count == 10);
    }
    PeakDetector rapid;
    int count = 0;
    for (int time = 0; time < 1000; time += 20)
        if (rapid.sample(time % 100 == 40 ? .8f : 0.f, time)) ++count;
    CHECK(count > 0 && count <= 5);
    PeakDetector loud;
    int accents = 0;
    for (int time = 0; time < 3000; time += 20) {
        if (loud.sample(time % 500 == 200 ? .96f : .83f, time)) ++accents;
    }
    CHECK(accents == 6);
    return 0;
}
