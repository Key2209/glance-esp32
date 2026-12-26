#include "components.h"
#include "lake.h"
#include <stdio.h>
#include <string.h>

static struct {
    lv_obj_t *rain, *date, *period, *time, *temp, *condition, *city, *cache;
    lv_timer_t *timer;
    unsigned tick;
    bool active;
} home;

static void animate(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    ++home.tick;
    lv_obj_invalidate(home.rain);
}

static void rainfall(lv_event_t *event)
{
    lv_area_t area;
    lv_obj_get_coords(home.rain, &area);
    bool snow = lake_snow();
    uint32_t seed = 127;
    for (int drop = 0; drop < 52; ++drop) {
        seed = seed * 1664525u + 1013904223u;
        unsigned speed = (snow ? 1 : 9) + drop % 3;
        int offset = ((seed >> 16) + home.tick * speed) % 186;
        int left = area.x1 + 34 + (int)(seed % 442) - offset / 7;
        int top = area.y1 + offset;
        if (snow) {
            left += lv_trigo_sin((home.tick * 5 + drop * 76) % 360) * 6 / 32768;
            draw_line(lv_event_get_layer(event), left, top, left, top + 1, 2 + drop % 3, WHITE, LV_OPA_70);
        } else {
            draw_line(lv_event_get_layer(event), left, top, left - 3, top + 11, 1, WHITE, LV_OPA_50);
        }
    }
}

void home_animate(bool active)
{
    active = active && desk.weather == DESK_RAIN;
    if (active == home.active) return;
    home.active = active;
    if (active) lv_timer_resume(home.timer);
    else lv_timer_pause(home.timer);
}

void home_create(lv_obj_t *page)
{
    lv_obj_t *card = box(page, 0, 0, 976, 324, CARD, 30);
    lv_obj_set_style_clip_corner(card, true, 0);
    lake_create(card, false);
    home.rain = box(card, 478, 8, 491, 202, CLEAR, 0);
    lv_obj_add_event_cb(home.rain, rainfall, LV_EVENT_DRAW_MAIN, NULL);
    button(card, 456, 0, 520, 324, NULL, CLEAR, INK, panel_click, PANEL_WEATHER);
    home.timer = lv_timer_create(animate, 100, NULL);
    lv_timer_pause(home.timer);
    home.date = label(card, 54, 52, 262, "", &desk_font_ui, WHITE);
    home.period = label(card, 301, 52, 136, "", &desk_font_ui, WHITE);
    lv_obj_set_style_text_align(home.period, LV_TEXT_ALIGN_RIGHT, 0);
    home.time = label(card, 45, 151, 410, "--:--", &desk_font_clock, WHITE);
    lv_obj_t *weather = button(card, 30, 226, 181, 72, NULL, CLEAR, INK, panel_click, PANEL_WEATHER);
    home.temp = label(weather, 21, 36, 76, "", &desk_font_bold, WHITE);
    home.condition = label(weather, 91, 36, 89, "", &desk_font_music, WHITE);
    lv_obj_t *location = button(card, 211, 226, 245, 72, NULL, CLEAR, INK, panel_click, PANEL_CITY);
    icon(location, 28, 36, ICO_MAP_PIN, WHITE);
    home.city = label(location, 50, 36, 191, "", &desk_font_music, WHITE);
    home.cache = label(card, 54, 299, 366, "", &desk_font_small, WHITE);
    mini_player(page);
}

void home_update(void)
{
    lake_update(false);
    lv_obj_set_flag(home.rain, LV_OBJ_FLAG_HIDDEN, desk.weather != DESK_RAIN);
    text(home.date, desk.date);
    text(home.period, !strcmp(desk.clock, "--:--") ? "" : desk.clock_estimated ? "近似时间" : desk.period);
    text(home.time, desk.clock);
    bool empty = desk.weather == DESK_NO_WEATHER;
    char value[64];
    snprintf(value, sizeof(value), "%d°", desk.temperature_c);
    text(home.temp, value);
    lv_obj_set_flag(home.temp, LV_OBJ_FLAG_HIDDEN, empty);
    int left = empty ? 24 : 91;
    if (lv_obj_get_x(home.condition) != left) {
        lv_obj_set_x(home.condition, left);
        lv_obj_set_width(home.condition, 180 - left);
    }
    text(home.condition, weather_description());
    text(home.city, weather_city());
    snprintf(value, sizeof(value), "缓存天气  ·  %s", desk.updated);
    text(home.cache, !empty && desk.weather_cached ? value : "");
}
