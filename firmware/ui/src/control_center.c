#include "components.h"
#include "lake.h"
#include <stdio.h>
#include <string.h>

static struct {
    lv_obj_t *switches[RADIO_COUNT], *glyphs[RADIO_COUNT], *captions[RADIO_COUNT];
    lv_obj_t *badges[2], *symbols[2], *states[2];
    lv_obj_t *portrait, *date, *hours, *minutes, *weather;
    level_t brightness, computer, speaker;
} center;

static void clock_create(lv_obj_t *parent)
{
    center.portrait = box(parent, 16, 16, 304, 568, CARD, 32);
    lv_obj_set_style_clip_corner(center.portrait, true, 0);
    lake_create(center.portrait, true);
    center.date = label(center.portrait, 8, 58, 288, "", &desk_font_ui, WHITE);
    center.hours = label(center.portrait, 27, 131, 110, "--", &desk_font_meter, WHITE);
    center.minutes = label(center.portrait, 167, 131, 110, "--", &desk_font_meter, WHITE);
    box(center.portrait, 146, 114, 12, 12, WHITE, LV_RADIUS_CIRCLE);
    box(center.portrait, 146, 141, 12, 12, WHITE, LV_RADIUS_CIRCLE);
    center.weather = label(center.portrait, 14, 207, 276, "", &desk_font_music, WHITE);
    lv_obj_set_style_text_align(center.date, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_align(center.hours, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_align(center.minutes, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_align(center.weather, LV_TEXT_ALIGN_CENTER, 0);
}

static void clock_update(void)
{
    lake_update(true);
    char value[180];
    snprintf(value, sizeof(value), "%s%s%s", desk.date, desk.period[0] ? "  " : "", desk.period);
    text(center.date, value);
    snprintf(value, sizeof(value), "%.2s", desk.clock);
    text(center.hours, value);
    text(center.minutes, strlen(desk.clock) == 5 ? desk.clock + 3 : "--");
    if (desk.weather == DESK_NO_WEATHER) snprintf(value, sizeof(value), "%s", weather_description());
    else snprintf(value, sizeof(value), "%s  ·  %d°  %s%s", weather_city(), desk.temperature_c,
                  weather_description(), desk.weather_cached ? "  缓存" : "");
    text(center.weather, value);
}

static void more_settings(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_close();
    connection_settings();
}

static void show_networks(lv_event_t *event)
{
    radio_kind_t kind = (radio_kind_t)(intptr_t)lv_event_get_user_data(event);
    panel_push(kind == RADIO_WIFI ? PANEL_WIFI : PANEL_BLUETOOTH);
}

static void connections(lv_obj_t *body)
{
    lv_obj_t *card = box(body, 20, 72, 312, 168, CARD, 26);
    for (int index = 0; index < RADIO_COUNT; ++index) {
        int top = 84 * index;
        lv_obj_t *target = button(card, 6, top + 6, 72, 72, NULL, CLEAR, INK, radio_toggle_click, index);
        center.switches[index] = box(target, 9, 9, 54, 54, SOFT, LV_RADIUS_CIRCLE);
        center.glyphs[index] = icon(center.switches[index], 27, 27, index ? ICO_BLUETOOTH : ICO_WIFI, MUTED);
        lv_obj_t *info = button(card, 79, top, 233, 84, NULL, CLEAR, INK, show_networks, index);
        label(info, 4, 27, 182, index ? "蓝牙" : "Wi-Fi", &desk_font_ui, INK);
        center.captions[index] = label(info, 4, 57, 182, "", &desk_font_music, MUTED);
        icon(info, 204, 42, ICO_CHEVRON_RIGHT, MUTED);
    }
    box(card, 83, 83, 208, 1, LINE, 0);
}

static void options(lv_obj_t *body)
{
    for (int index = 0; index < 2; ++index) {
        int width = index ? 324 : 312;
        lv_obj_t *item = box(body, index ? 344 : 20, 252, width, 80, CARD, 26);
        tap(item, send_click, index ? DESK_TOGGLE_MOTION : DESK_TOGGLE_NIGHT);
        center.badges[index] = box(item, 16, 14, 52, 52, SOFT, LV_RADIUS_CIRCLE);
        center.symbols[index] = icon(center.badges[index], 26, 26, index ? ICO_WAVES : ICO_MOON, MUTED);
        label(item, 83, 40, 120, index ? "界面动效" : "夜间模式", &desk_font_ui, INK);
        center.states[index] = label(item, width - 105, 40, 81, "", &desk_font_small, MUTED);
        lv_obj_set_style_text_align(center.states[index], LV_TEXT_ALIGN_RIGHT, 0);
    }
}

void quick_create(lv_obj_t *body)
{
    clock_create(lv_obj_get_parent(body));
    label(body, 30, 36, 240, "控制中心", &desk_font_ui, INK);
    lv_obj_t *settings = button(body, 552, 9, 54, 54, NULL, CARD, INK, more_settings, 0);
    icon(settings, 27, 27, ICO_SETTINGS, INK);
    connections(body);
    music_quick_create(box(body, 344, 72, 324, 168, CARD, 26));
    options(body);
    lv_obj_t *levels = box(body, 20, 344, 648, 200, CARD, 26);
    level_create(&center.brightness, levels, 12, 36, 614, DESK_SET_BRIGHTNESS);
    level_create(&center.computer, levels, 12, 102, 614, DESK_SET_PC_VOLUME);
    level_create(&center.speaker, levels, 12, 168, 614, DESK_SET_VOLUME);
    box(body, 298, 553, 92, 5, SWITCH_OFF, 3);
}

static void update_connections(bool compact)
{
    for (int index = 0; index < RADIO_COUNT; ++index) {
        const radio_state_t *state = &desk.radios[index];
        bool active = state->enabled && state->phase != RADIO_UNAVAILABLE;
        lv_obj_set_state(lv_obj_get_parent(center.switches[index]), LV_STATE_DISABLED,
                         state->phase == RADIO_UNAVAILABLE || state->phase == RADIO_STARTING);
        background(center.switches[index], active ? NAV : compact ? CARD : SOFT);
        foreground(center.glyphs[index], active ? WHITE : MUTED);
        text(center.glyphs[index], index == RADIO_WIFI ? (active ? ICO_WIFI : ICO_WIFI_OFF) :
             !active ? ICO_BLUETOOTH_OFF : state->connected ? ICO_BLUETOOTH_CONNECTED : ICO_BLUETOOTH);
        const char *caption = radio_caption(state);
        if (compact && state->enabled && state->phase == RADIO_IDLE)
            caption = state->connected ? "已连接" : "未连接";
        text(center.captions[index], caption);
    }
}

void quick_update(void)
{
    clock_update();
    update_connections(false);
    for (int index = 0; index < 2; ++index) {
        bool active = index ? desk.motion : desk.night;
        lv_color_t accent = lv_color_hex(index ? 0x008A86 : 0x7354DE);
        lv_color_t fill = active ? accent : color(SOFT);
        if (!lv_color_eq(lv_obj_get_style_bg_color(center.badges[index], 0), fill))
            lv_obj_set_style_bg_color(center.badges[index], fill, 0);
        foreground(center.symbols[index], active ? WHITE : MUTED);
        text(center.states[index], active ? "已开启" : "已关闭");
    }
    music_quick_update();
    level_update(&center.brightness);
    level_update(&center.computer);
    level_update(&center.speaker);
}

static void expand_center(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_close();
    desk_ui_quick();
}

static void slide_in(void *object, int32_t offset)
{
    lv_obj_set_style_translate_y(object, offset, 0);
}

static void fold(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_close();
}

void dropdown_create(lv_obj_t *shade)
{
    const int width = 476;
    lv_obj_t *sheet = box(shade, (DESK_WIDTH - width) / 2, 66, width, 284, CARD, 30);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_shadow_color(sheet, lv_color_hex(0x091635), 0);
    lv_obj_set_style_shadow_opa(sheet, LV_OPA_20, 0);
    lv_obj_set_style_shadow_width(sheet, 22, 0);
    lv_obj_set_style_shadow_offset_y(sheet, 6, 0);
    for (int index = 0; index < RADIO_COUNT; ++index) {
        int left = 10 + 232 * index;
        lv_obj_t *tile = box(sheet, left, 10, 224, 72, SOFT, 22);
        lv_obj_t *target = button(tile, 0, 2, 68, 68, NULL, CLEAR, INK, radio_toggle_click, index);
        center.switches[index] = box(target, 9, 9, 50, 50, SOFT, LV_RADIUS_CIRCLE);
        center.glyphs[index] = icon(center.switches[index], 25, 25, index ? ICO_BLUETOOTH : ICO_WIFI, MUTED);
        lv_obj_t *info = button(tile, 68, 0, 156, 72, NULL, CLEAR, INK, show_networks, index);
        label(info, 2, 22, 115, index ? "蓝牙" : "Wi-Fi", &desk_font_ui, INK);
        center.captions[index] = label(info, 2, 50, 123, "", &desk_font_music, MUTED);
        icon(info, 136, 36, ICO_CHEVRON_RIGHT, MUTED);
    }
    compact_level_create(&center.brightness, sheet, 124, DESK_SET_BRIGHTNESS);
    compact_level_create(&center.computer, sheet, 188, DESK_SET_PC_VOLUME);
    box(sheet, 20, 221, 436, 1, LINE, 0);
    lv_obj_t *dismiss = button(sheet, 10, 225, 292, 58, NULL, CLEAR, INK, fold, 0);
    box(dismiss, 188, 42, 80, 5, SWITCH_OFF, 3);
    lv_obj_t *more = button(sheet, 311, 223, 155, 58, NULL, CLEAR, SEA, expand_center, 0);
    label(more, 23, 29, 93, "控制中心", &desk_font_ui, SEA);
    icon(more, 122, 29, ICO_CHEVRON_RIGHT, SEA);
    if (desk.motion) {
        lv_anim_t enter;
        lv_anim_init(&enter);
        lv_anim_set_var(&enter, sheet);
        lv_anim_set_exec_cb(&enter, slide_in);
        lv_anim_set_values(&enter, -22, 0);
        lv_anim_set_duration(&enter, 155);
        lv_anim_set_path_cb(&enter, lv_anim_path_ease_out);
        lv_anim_start(&enter);
    }
}

void dropdown_update(void)
{
    update_connections(true);
    level_update(&center.brightness);
    level_update(&center.computer);
}
