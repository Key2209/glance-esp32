#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

enum { AUTO_CITY = 3, CITY_COUNT = 4, WEATHER_V1 = 1 };

typedef struct {
    char city[96];
    double latitude, longitude;
} weather_place_t;

typedef struct {
    int64_t observed;
    char location[96];
    uint8_t version, city, code;
    int8_t temperature;
} weather_sample_t;

extern const weather_place_t weather_places[CITY_COUNT];
bool weather_parse_place(const char *body, weather_place_t *place);
bool weather_parse_current(const char *body, time_t now, weather_sample_t *sample);
bool weather_cache_valid(int64_t observed, time_t now);
const char *weather_code_description(int code);
void weather_sun_times(const weather_place_t *place, const struct tm *date, int utc_offset_minutes,
                       int *sunrise, int *sunset);
