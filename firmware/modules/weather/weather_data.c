#include "weather_data.h"
#include "cJSON.h"
#include <math.h>
#include <string.h>

const weather_place_t weather_places[CITY_COUNT] = {
    {"上海", 31.23, 121.47},
    {"杭州", 30.27, 120.16},
    {"深圳", 22.54, 114.06},
    {"自动定位", 0, 0}
};

void weather_sun_times(const weather_place_t *place, const struct tm *date, int utc_offset_minutes,
                       int *sunrise, int *sunset)
{
    *sunrise = *sunset = -1;
    if (!place->city[0] || fabs(place->latitude) >= 90 || fabs(place->longitude) > 180) return;

    const int year = date->tm_year + 1900;
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const double radians = 0.017453292519943295;
    const double angle = 360 * radians * date->tm_yday / (leap ? 366 : 365);
    const double equation = 229.18 * (0.000075 + 0.001868 * cos(angle) - 0.032077 * sin(angle)
                                     - 0.014615 * cos(2 * angle) - 0.040849 * sin(2 * angle));
    const double declination = 0.006918 - 0.399912 * cos(angle) + 0.070257 * sin(angle)
                               - 0.006758 * cos(2 * angle) + 0.000907 * sin(2 * angle)
                               - 0.002697 * cos(3 * angle) + 0.001480 * sin(3 * angle);
    const double latitude = place->latitude * radians;
    const double cosine = (cos(90.833 * radians) - sin(latitude) * sin(declination))
                          / (cos(latitude) * cos(declination));
    if (!(cosine > -1 && cosine < 1)) return;

    const double noon = 720 - 4 * place->longitude - equation + utc_offset_minutes;
    const double half_day = 4 * acos(cosine) / radians;
    int rise = (int)lround(noon - half_day);
    int set = (int)lround(noon + half_day);
    if (rise < 0 || set >= 1440 || rise >= set) return;
    *sunrise = rise;
    *sunset = set;
}

const char *weather_code_description(int code)
{
    switch (code) {
    case 0: return "晴";
    case 1: return "少云";
    case 2: return "多云";
    case 3: return "阴";
    case 45: case 48: return "雾";
    case 51: case 53: case 55: return "毛毛雨";
    case 56: case 57: case 66: case 67: return "冻雨";
    case 61: return "小雨";
    case 63: return "中雨";
    case 65: return "大雨";
    case 71: case 77: return "小雪";
    case 73: return "中雪";
    case 75: return "大雪";
    case 80: case 81: case 82: return "阵雨";
    case 85: case 86: return "阵雪";
    case 95: return "雷雨";
    case 96: case 99: return "冰雹";
    default: return NULL;
    }
}

bool weather_parse_place(const char *body, weather_place_t *place)
{
    cJSON *root = cJSON_ParseWithOpts(body, NULL, true);
    if (!root) return false;
    const char *city = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "city"));
    const double latitude = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(root, "latitude"));
    const double longitude = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(root, "longitude"));
    bool valid = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "success"))
        && city && *city && strlen(city) < sizeof(place->city) && !strpbrk(city, "\r\n\t")
        && latitude >= -90 && latitude <= 90 && longitude >= -180 && longitude <= 180;
    if (valid) {
        strcpy(place->city, city);
        place->latitude = latitude;
        place->longitude = longitude;
    }
    cJSON_Delete(root);
    return valid;
}

bool weather_cache_valid(int64_t observed, time_t now)
{
    return observed >= now - 24 * 3600 && observed <= now + 900;
}

bool weather_parse_current(const char *body, time_t now, weather_sample_t *sample)
{
    cJSON *root = cJSON_ParseWithOpts(body, NULL, true);
    if (!root) return false;
    const cJSON *current = cJSON_GetObjectItemCaseSensitive(root, "current");
    const cJSON *units = cJSON_GetObjectItemCaseSensitive(root, "current_units");
    const char *unit = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(units, "temperature_2m"));
    const double measured = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(current, "time"));
    const double temperature = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(current, "temperature_2m"));
    const double code = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(current, "weather_code"));
    bool valid = unit && strcmp(unit, "°C") == 0
        && measured >= now - 7200 && measured <= now + 900
        && temperature >= -100 && temperature <= 70
        && code >= 0 && code <= 99 && code == (int)code && weather_code_description((int)code);
    if (valid) {
        sample->observed = (int64_t)measured;
        sample->temperature = (int8_t)lround(temperature);
        sample->code = (uint8_t)code;
        sample->version = WEATHER_V1;
    }
    cJSON_Delete(root);
    return valid;
}
