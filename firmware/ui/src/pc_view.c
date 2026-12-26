#include "components.h"
#include <stdio.h>

static struct {
    lv_obj_t *values[2], *units[2], *charts[2], *status, *updated, *action;
    lv_obj_t *battery_text[2], *battery_fill[2];
    int battery_level[2];
    bool battery_night;
    unsigned last_sample;
    lv_obj_t *screen;
} pc;

static void battery_create(lv_obj_t *strip, int index, int left)
{
    label(strip, left, 32, 105, index ? "键盘" : "鼠标", &desk_font_music, MUTED);
    box(strip, left, 58, 35, 19, MUTED, 5);
    box(strip, left + 2, 60, 31, 15, CARD, 3);
    box(strip, left + 36, 64, 3, 7, MUTED, 2);
    pc.battery_fill[index] = box(strip, left + 4, 62, 27, 11, SEA, 2);
    pc.battery_text[index] = label(strip, left + 48, 67, LV_SIZE_CONTENT, "--", &desk_font_bold, INK);
    pc.battery_level[index] = -1;
}

static void battery_update(int index, int percent)
{
    if (!desk.connected) percent = BATTERY_UNKNOWN;
    if (pc.battery_level[index] == percent && pc.battery_night == desk.night) return;
    pc.battery_level[index] = percent;
    const bool known = percent >= 0 && percent <= 100;
    const tone_t tone = !known ? MUTED : percent <= 20 ? ORANGE : SEA;
    char value[8] = "--";
    if (known) snprintf(value, sizeof value, "%d%%", percent);
    text(pc.battery_text[index], value);
    foreground(pc.battery_text[index], known && percent > 20 ? INK : tone);
    background(pc.battery_fill[index], tone);
    lv_obj_set_flag(pc.battery_fill[index], LV_OBJ_FLAG_HIDDEN, !known || !percent);
    if (known && percent) lv_obj_set_width(pc.battery_fill[index], (27 * percent + 99) / 100);
}

static void graph(lv_event_t *event)
{
    int kind = (int)(intptr_t)lv_event_get_user_data(event);
    lv_area_t area;
    lv_obj_get_coords(pc.charts[kind], &area);
    lv_layer_t *layer = lv_event_get_layer(event);
    const uint8_t *readings = kind ? desk.memory : desk.cpu;
    tone_t shade = !desk.connected ? MUTED : kind ? ORANGE : SEA;
    for (int index = 0; index <= 4; ++index) {
        int top = area.y2 - index * 25 - 2;
        draw_line(layer, area.x1, top, area.x2, top, 1, LINE, LV_OPA_COVER);
    }
    int prev_x = 0, prev_y = 0;
    for (int index = 0; index < DESK_SAMPLES; ++index) {
        if (desk.samples < (unsigned)(DESK_SAMPLES - index)) continue;
        int left = area.x1 + 4 + index * (lv_area_get_width(&area) - 9) / (DESK_SAMPLES - 1);
        int top = area.y2 - 3 - readings[index];
        if (prev_x) {
            for (int step = prev_x; step < left; ++step) {
                int start = prev_y + (top - prev_y) * (step - prev_x) / (left - prev_x);
                draw_line(layer, step, start, step, area.y2 - 3, 1, shade, LV_OPA_10);
            }
            draw_line(layer, prev_x, prev_y, left, top, 4, shade, LV_OPA_COVER);
        }
        prev_x = left;
        prev_y = top;
    }
}

static void manage(lv_event_t *event)
{
    LV_UNUSED(event);
    connection_settings();
}

void pc_create(lv_obj_t *page)
{
    for (int index = 0; index < 2; ++index) {
        lv_obj_t *card = box(page, index * 496, 0, 480, 324, CARD, 28);
        lv_obj_t *symbol = box(card, 26, 23, 49, 49, index ? PEACH : FOAM, 17);
        icon(symbol, 24, 24, index ? ICO_MEMORY_STICK : ICO_CPU, index ? ORANGE : SEA);
        label(card, 90, 47, 236, index ? "内存占用" : "CPU 使用率", &desk_font_ui, INK);
        pc.values[index] = label(card, 25, 116, 204, "", &desk_font_meter, INK);
        pc.units[index] = label(card, 143, 129, 64, "%", &desk_font_bold, MUTED);
        label(card, 363, 47, 100, "PC", &desk_font_small, MUTED);
        pc.charts[index] = box(card, 29, 165, 422, 107, CLEAR, 0);
        lv_obj_add_event_cb(pc.charts[index], graph, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)index);
        label(card, 29, 294, 145, "31 秒前", &desk_font_small, MUTED);
        label(card, 412, 294, 54, "最新", &desk_font_small, MUTED);
    }
    lv_obj_t *strip = box(page, 0, 338, 976, 100, CARD, 26);
    icon(strip, 48, 50, ICO_MONITOR, SEA);
    pc.status = label(strip, 82, 34, 176, "", &desk_font_ui, INK);
    pc.updated = label(strip, 82, 68, 176, "", &desk_font_small, MUTED);
    box(strip, 266, 24, 1, 52, LINE, 0);
    battery_create(strip, 0, 290);
    battery_create(strip, 1, 440);
    pc.screen = button(strip, 590, 21, 172, 58, "扩展屏幕", FOAM, SEA, panel_click, PANEL_SCREEN);
    pc.action = button(strip, 779, 21, 170, 58, "管理连接", NAV, NAV_TEXT, manage, 0);

}

void pc_update(void)
{
    lv_obj_set_flag(pc.screen, LV_OBJ_FLAG_HIDDEN, !desk.screen_sources);
    char value[120];
    for (int index = 0; index < 2; ++index) {
        unsigned reading = (index ? desk.memory : desk.cpu)[DESK_SAMPLES - 1];
        snprintf(value, sizeof(value), "%u", reading);
        text(pc.values[index], desk.samples ? value : "--");
        lv_obj_set_x(pc.units[index], reading == 100 ? 190 : reading < 10 ? 87 : 140);
        lv_obj_set_flag(pc.units[index], LV_OBJ_FLAG_HIDDEN, !desk.samples);
        if (desk.samples != pc.last_sample || !desk.connected) lv_obj_invalidate(pc.charts[index]);
    }
    pc.last_sample = desk.samples;
    battery_update(0, desk.mouse_battery);
    battery_update(1, desk.keyboard_battery);
    pc.battery_night = desk.night;
    text(pc.status, desk.connected ? "电脑已连接" : "电脑离线");
    if (desk.connected && desk.samples) snprintf(value, sizeof(value), "最近更新 %s", desk.sampled);
    else if (desk.connected) snprintf(value, sizeof(value), "等待电脑发送数据");
    else if (desk.samples) snprintf(value, sizeof(value), "上次读数 %s", desk.sampled);
    else snprintf(value, sizeof(value), "启动电脑助手");
    text(pc.updated, value);
}
