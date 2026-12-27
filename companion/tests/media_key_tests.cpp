#include "app/MediaKey.h"
#include "adapters/windows/SystemAudio.h"
#include <iostream>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition " failed\n"; \
        return 1; \
    } \
} while (false)

int main()
{
    const auto parse = [](const QByteArray &fields) {
        return glance::MediaKey::parse("GL1 KEY deadbeef " + fields, "deadbeef");
    };
    const auto toggle = parse("14 TOGGLE");
    CHECK(toggle && toggle->request == 14 && toggle->verb == "TOGGLE" && toggle->value == -1);
    CHECK(parse("1 PREV") && parse("999999999 NEXT") && parse("3 STOP"));
    for (const QByteArray &verb : {"BRIGHT", "MUSICVOL", "WEBVOL", "GAMEVOL"}) {
        CHECK(parse("1 " + verb + " 0") && parse("2 " + verb + " 100"));
        CHECK(!parse("3 " + verb + " 101") && !parse("4 " + verb + " -1"));
    }
    CHECK(parse("1 OUTPUT 7") && !parse("1 OUTPUT 8") && !parse("1 OUTPUT 01"));
    CHECK(parse("1 SCENE 0") && parse("1 SCENE 1") && !parse("1 SCENE 2") && !parse("1 SCENE cmd.exe"));
    CHECK(parse("4 VOL 0") && parse("4 VOL 100") && parse("3 MUTE 0") && parse("3 MUTE 1"));
    const auto seek = parse("4 SEEK 183");
    CHECK(seek && seek->verb == "SEEK" && seek->value == 183);
    for (const auto *fields : {"0 VOL 1", "01 VOL 1", "1000000000 PREV", "1 VOL 101", "2 VOL",
                               "2 VOL -1", "2 VOL 02", "2 VOL 2147483648", "3 MUTE 2", "3 MUTE 0 1",
                               "4 SEEK -2", "4 SEEK 86401", "4 SEEK 1.5", "4 NEXT 2", "5 UNKNOWN"})
        CHECK(!parse(fields));
    CHECK(!glance::MediaKey::parse("GL1 KEY 12345678 4 VOL 12", "deadbeef"));
    CHECK(glance::AudioState{}.volume == 101);
    CHECK(glance::SystemAudio::execute("VOL", 101) == "UNSUPPORTED");
    CHECK(glance::SystemAudio::execute("MUTE", -1) == "UNSUPPORTED");
    return 0;
}
