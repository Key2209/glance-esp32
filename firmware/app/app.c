#include "app.h"
#include <stdio.h>
#include <string.h>

void app_init(desk_model_t *model)
{
    memset(model, 0, sizeof(*model));
    model->brightness = 85;
    model->volume = 25;
    model->mouse_battery = model->keyboard_battery = BATTERY_UNKNOWN;
    model->city = 3;
    model->clock_estimated = true;
    model->motion = true;
    model->weather = DESK_NO_WEATHER;
    model->weather_code = -1;
    model->sunrise_minute = model->sunset_minute = -1;
    strcpy(model->updated, "--:--");
    strcpy(model->sampled, "--:--");
    app_clock(model, 0);
}

void app_record_rates(desk_model_t *model)
{
    for (int direction = 0; direction < 2; ++direction) {
        int64_t *rates = model->rates[direction];
        memmove(rates, rates + 1, (DESK_SAMPLES - 1) * sizeof(*rates));
        rates[DESK_SAMPLES - 1] = direction ? model->desktop.up : model->desktop.down;
    }
    ++model->rate_samples;
}

bool app_local_action(desk_model_t *model, desk_action_t action, int value)
{
    switch (action) {
        case DESK_SELECT_SCREEN:
            if (value != SCREEN_LOCAL && value != SCREEN_SERIAL && value != SCREEN_VENDOR) return false;
            if (value && !(model->screen_sources & value)) return false;
            model->screen_source = value;
            model->screen_phase = SCREEN_WAITING;
            break;
        case DESK_TOGGLE_NIGHT: model->night = !model->night; break;
        case DESK_TOGGLE_MOTION: model->motion = !model->motion; break;
        case DESK_TOGGLE_FORMAT: model->twelve_hour = !model->twelve_hour; break;
        case DESK_SET_BRIGHTNESS:
            model->brightness = value < 15 ? 15 : value > 100 ? 100 : value;
            break;
        case DESK_SET_VOLUME:
            model->volume = value < 0 ? 0 : value > 100 ? 100 : value;
            if (model->volume > 0) model->muted = false;
            break;
        case DESK_TOGGLE_MUTE: model->muted = !model->muted; break;
        case DESK_SET_CITY:
            if ((unsigned)value > DESK_CHOICES) return false;
            model->city = value;
            break;
        default: return false;
    }
    return true;
}

void app_clock(desk_model_t *model, time_t now)
{
    static const char *const weekdays[] = {"日", "一", "二", "三", "四", "五", "六"};
    struct tm local;
    if (!localtime_r(&now, &local) || local.tm_year < 120) {
        model->local_minute = -1;
        model->sunrise_minute = model->sunset_minute = -1;
        strcpy(model->clock, "--:--");
        strcpy(model->date, "未校时");
        model->period[0] = 0;
        return;
    }
    model->local_minute = local.tm_hour * 60 + local.tm_min;
    strftime(model->clock, sizeof(model->clock), model->twelve_hour ? "%I:%M" : "%H:%M", &local);
    snprintf(model->date, sizeof(model->date), "%d月%d日    星期%s", local.tm_mon + 1,
             local.tm_mday, weekdays[local.tm_wday]);
    strcpy(model->period, model->twelve_hour ? (local.tm_hour < 12 ? "AM" : "PM") : "");
}
