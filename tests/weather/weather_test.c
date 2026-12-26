#include "weather_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_sun_times(void)
{
    int rise, set;
    const weather_place_t *shanghai = &weather_places[0];
    struct tm summer = {.tm_year = 126, .tm_yday = 171};
    struct tm winter = {.tm_year = 126, .tm_yday = 354};
    weather_sun_times(shanghai, &summer, 480, &rise, &set);
    assert(rise >= 280 && rise <= 300 && set >= 1130 && set <= 1150);
    int shifted_rise, shifted_set;
    weather_sun_times(shanghai, &summer, 540, &shifted_rise, &shifted_set);
    assert(shifted_rise == rise + 60 && shifted_set == set + 60);
    weather_sun_times(shanghai, &winter, 480, &rise, &set);
    assert(rise >= 400 && rise <= 420 && set >= 1010 && set <= 1030);
    const weather_place_t polar = {"North", 80, 0}, unknown = {0};
    weather_sun_times(&polar, &summer, 0, &rise, &set);
    assert(rise == -1 && set == -1);
    weather_sun_times(&unknown, &summer, 0, &rise, &set);
    assert(rise == -1 && set == -1);
}

int main(void)
{
    check_sun_times();
    const time_t now = 1800000000;
    assert(weather_cache_valid(now - 86400, now));
    assert(!weather_cache_valid(now - 86401, now));
    assert(weather_cache_valid(now + 900, now));
    assert(!weather_cache_valid(now + 901, now));

    weather_place_t place = {0};
    assert(weather_parse_place("{\"success\":true,\"city\":\"上海\",\"latitude\":31.2,\"longitude\":121.5}", &place));
    assert(strcmp(place.city, "上海") == 0);
    assert(!weather_parse_place("{\"success\":false}", &place));
    assert(!weather_parse_place("{\"success\":true,\"city\":\"A\",\"latitude\":91,\"longitude\":1}", &place));

    weather_sample_t sample = {0};
    const char *format = "{\"current_units\":{\"temperature_2m\":\"°C\"},"
        "\"current\":{\"time\":%lld,\"temperature_2m\":-2.7,\"weather_code\":%d}}";
    char data[256];
    snprintf(data, sizeof data, format, (long long)now, 61);
    assert(weather_parse_current(data, now, &sample));
    assert(sample.temperature == -3 && sample.observed == now && sample.code == 61);
    assert(!weather_parse_current(data, now + 7201, &sample));
    assert(!weather_parse_current(data, now - 901, &sample));
    snprintf(data, sizeof data, format, (long long)now, 4);
    assert(!weather_parse_current(data, now, &sample));
    assert(!weather_parse_current("{}", now, &sample));
    assert(!weather_parse_current("{", now, &sample));
    puts("Weather cache, parsing and solar time tests passed");
    return 0;
}
