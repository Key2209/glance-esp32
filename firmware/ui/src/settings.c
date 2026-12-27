#include "components.h"
#include <stdio.h>
#include <string.h>

enum { CONNECTIONS, DISPLAY, TIME, ABOUT, SECTION_COUNT };
enum { ROW_FIRST = 117, ROW_STEP = 84, ROW_HEIGHT = 80, ROW_SWITCH = 559 };
static const char *const names[] = {"连接与设备", "显示与声音", "时间与天气", "关于设备"};
static const char *const glyphs[] = {ICO_WIFI, ICO_SUN, ICO_CLOCK_3, ICO_INFO};
static struct {
    lv_obj_t *pages[SECTION_COUNT], *tabs[SECTION_COUNT], *icons[SECTION_COUNT], *names[SECTION_COUNT];
    lv_obj_t *wifi, *bt, *format, *motion, *night, *network, *audio, *host, *connection, *sound_test;
    lv_obj_t *city, *weather, *time, *framework;
    level_t brightness, volume, pc_volume;
    int section;
    bool dark;
} settings;

typedef struct {
    uint32_t sent_at;
    int target;
    bool pending;
} adjustment_t;

static adjustment_t *adjustment(desk_action_t action)
{
    static adjustment_t computer, monitor, music, browser, game;
    switch (action) {
        case DESK_SET_PC_VOLUME: return &computer;
        case DESK_SET_MONITOR: return &monitor;
        case DESK_SET_MUSIC_VOLUME: return &music;
        case DESK_SET_BROWSER_VOLUME: return &browser;
        case DESK_SET_GAME_VOLUME: return &game;
        default: return NULL;
    }
}

static int level_read(desk_action_t action)
{
    if (action == DESK_SET_BRIGHTNESS) return desk.brightness;
    if (action == DESK_SET_VOLUME) return desk.audio_available ? desk.volume : -1;
    if (!desk.connected) return -1;
    if (action == DESK_SET_PC_VOLUME) return desk.pc_volume_available ? desk.pc_volume : -1;
    if (!desk.desktop.valid) return -1;
    switch (action) {
        case DESK_SET_MONITOR: return desk.desktop.brightness;
        case DESK_SET_MUSIC_VOLUME: return desk.desktop.music;
        case DESK_SET_BROWSER_VOLUME: return desk.desktop.browser;
        case DESK_SET_GAME_VOLUME: return desk.desktop.game;
        default: return -1;
    }
}

static void level_caption(level_t *level, int value)
{
    char caption[16];
    snprintf(caption, sizeof(caption), "%d%%", value);
    text(level->value, caption);
}

static void level_changed(lv_event_t *event)
{
    level_t *level = lv_event_get_user_data(event);
    int value = lv_slider_get_value(level->track);
    level_caption(level, value);
    if (!adjustment(level->action))
        send_action(level->action, value);
}

static void level_released(lv_event_t *event)
{
    level_t *level = lv_event_get_user_data(event);
    int value = lv_slider_get_value(level->track);
    adjustment_t *request = adjustment(level->action);
    int current = level_read(level->action);
    if (lv_event_get_code(event) == LV_EVENT_RELEASED && current >= 0 && current <= 100 &&
        value != (request->pending ? request->target : current)) {
        *request = (adjustment_t){.target = value, .sent_at = lv_tick_get(), .pending = true};
        send_action(level->action, value);
    }
    level_update(level);
}

static void make_level(level_t *level, lv_obj_t *parent, int left, int middle, int width,
                       desk_action_t action, bool compact)
{
    level->action = action;
    bool volume = action == DESK_SET_VOLUME || action == DESK_SET_PC_VOLUME;
    bool pc = action == DESK_SET_PC_VOLUME;
    const char *title = pc ? "电脑音量" : volume ? "本机音量" : "屏幕亮度";
    const char *glyph = volume ? ICO_VOLUME_2 : ICO_SUN;
    switch (action) {
        case DESK_SET_MONITOR: title = "外接亮度"; glyph = ICO_MONITOR; break;
        case DESK_SET_MUSIC_VOLUME: title = "QQ 音乐"; glyph = ICO_MUSIC_2; break;
        case DESK_SET_BROWSER_VOLUME: title = "浏览器"; glyph = ICO_LAYERS; break;
        case DESK_SET_GAME_VOLUME: title = "游戏"; glyph = ICO_AUDIO_LINES; break;
        default: break;
    }
    lv_obj_t *symbol = box(parent, left, middle - 26, 52, 52, CLEAR, 0);
    level->icon = icon(symbol, 26, 26, glyph, SEA);
    if (volume) tap(symbol, send_click, pc ? DESK_TOGGLE_PC_MUTE : DESK_TOGGLE_MUTE);
    if (!compact)
        label(parent, left + 59, middle, 104, title, &desk_font_ui, INK);
    level->value = label(parent, left + width - 73, middle, 79, "", &desk_font_small, MUTED);
    lv_obj_set_style_text_align(level->value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_t *slider = lv_slider_create(parent);
    level->track = slider;
    lv_obj_remove_style_all(slider);
    int inset = compact ? 70 : 171;
    lv_obj_set_pos(slider, left + inset, middle - 5);
    lv_obj_set_size(slider, width - inset - 84, 10);
    lv_obj_set_ext_click_area(slider, 24);
    lv_obj_add_flag(slider, LV_OBJ_FLAG_PRESS_LOCK);
    lv_slider_set_range(slider, action == DESK_SET_BRIGHTNESS ? 15 : 0, 100);
    const lv_part_t parts[] = {LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB};
    for (int index = 0; index < 3; ++index) {
        lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, parts[index]);
        lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, parts[index]);
    }
    lv_obj_set_style_pad_all(slider, 10, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 12, LV_PART_KNOB | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(slider, 1, LV_PART_KNOB);
    lv_obj_set_style_border_color(slider, lv_color_hex(0xc6ccd6), LV_PART_KNOB);
    lv_obj_set_style_bg_color(slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_add_event_cb(slider, level_changed, LV_EVENT_VALUE_CHANGED, level);
    if (adjustment(action)) {
        lv_obj_add_event_cb(slider, level_released, LV_EVENT_RELEASED, level);
        lv_obj_add_event_cb(slider, level_released, LV_EVENT_PRESS_LOST, level);
    }
}

void level_create(level_t *level, lv_obj_t *parent, int left, int middle, int width, desk_action_t action)
{
    make_level(level, parent, left, middle, width, action, false);
}

void compact_level_create(level_t *level, lv_obj_t *parent, int middle, desk_action_t action)
{
    make_level(level, parent, 16, middle, 456, action, true);
    lv_obj_set_x(level->value, 385);
}

void level_update(level_t *level)
{
    bool pc = level->action == DESK_SET_PC_VOLUME;
    bool volume = pc || level->action == DESK_SET_VOLUME;
    bool muted = pc ? desk.pc_muted : volume && desk.muted;
    int value = level_read(level->action);
    bool unavailable = value < 0 || value > 100;
    adjustment_t *request = adjustment(level->action);
    if (request && request->pending) {
        bool failed = !desk.control_pending && desk.control_result[0] && strcmp(desk.control_result, "OK");
        if (unavailable || failed || lv_tick_elaps(request->sent_at) > 4800 ||
            (!desk.control_pending && value == request->target)) {
            request->pending = false;
        } else {
            value = request->target;
        }
    }
    lv_obj_set_state(level->track, LV_STATE_DISABLED, unavailable);
    if (volume) {
        lv_obj_set_state(lv_obj_get_parent(level->icon), LV_STATE_DISABLED, unavailable || (pc && desk.control_pending));
        text(level->icon, !unavailable && !muted && value ? ICO_VOLUME_2 : ICO_VOLUME_X);
    }
    foreground(level->icon, unavailable ? MUTED : muted ? ORANGE : SEA);
    lv_color_t shade = color(unavailable || muted ? SWITCH_OFF : SEA);
    if (!lv_color_eq(lv_obj_get_style_bg_color(level->track, LV_PART_INDICATOR), shade) ||
        !lv_color_eq(lv_obj_get_style_bg_color(level->track, LV_PART_MAIN), color(LINE))) {
        lv_obj_set_style_bg_color(level->track, color(LINE), LV_PART_MAIN);
        lv_obj_set_style_bg_color(level->track, shade, LV_PART_INDICATOR);
    }
    if (!unavailable && lv_slider_is_dragged(level->track)) return;
    lv_slider_set_value(level->track, unavailable ? 0 : value, LV_ANIM_OFF);
    if (unavailable) text(level->value, request && !desk.connected ? "离线" : "不可用");
    else if (muted) text(level->value, "静音");
    else level_caption(level, value);
}

static lv_obj_t *toggle(lv_obj_t *parent, int left, int middle, lv_event_cb_t callback, int action)
{
    lv_obj_t *target = button(parent, left, middle - 29, 90, 58, NULL, CLEAR, INK, callback, action);
    lv_obj_t *rail = box(target, 15, 11, 60, 36, SWITCH_OFF, 18);
    box(rail, 3, 3, 30, 30, WHITE, LV_RADIUS_CIRCLE);
    return rail;
}

lv_obj_t *toggle_create(lv_obj_t *parent, int left, int middle, desk_action_t action)
{
    return toggle(parent, left, middle, send_click, action);
}

lv_obj_t *radio_toggle_create(lv_obj_t *parent, int left, int middle, radio_kind_t kind)
{
    return toggle(parent, left, middle, radio_toggle_click, kind);
}

void toggle_update(lv_obj_t *toggle, bool on)
{
    lv_color_t fill = on ? lv_color_hex(desk.night ? 0x30d158 : 0x34c759) : color(SWITCH_OFF);
    if (!lv_color_eq(lv_obj_get_style_bg_color(toggle, 0), fill)) lv_obj_set_style_bg_color(toggle, fill, 0);
    lv_obj_t *knob = lv_obj_get_child(toggle, 0);
    int position = on ? 27 : 3;
    if (lv_obj_get_style_x(knob, 0) != position) lv_obj_set_x(knob, position);
}

static void select_section(int section)
{
    if (section == settings.section && settings.dark == desk.night) return;
    settings.section = section;
    settings.dark = desk.night;
    for (int index = 0; index < SECTION_COUNT; ++index) {
        bool active = index == section;
        lv_obj_set_flag(settings.pages[index], LV_OBJ_FLAG_HIDDEN, !active);
        background(settings.tabs[index], active ? NAV : CARD);
        foreground(settings.names[index], active ? NAV_TEXT : INK);
        foreground(settings.icons[index], active ? NAV_TEXT : SEA);
    }
}

static void section_click(lv_event_t *event)
{
    select_section((int)(intptr_t)lv_event_get_user_data(event));
}

void connection_settings(void)
{
    desk_ui_show(DESK_SETTINGS);
    select_section(CONNECTIONS);
}

static lv_obj_t *row(lv_obj_t *page, int index, const char *symbol, const char *title, int width)
{
    int middle = ROW_FIRST + index * ROW_STEP;
    if (index) box(page, 91, middle - ROW_STEP / 2, 543, 1, LINE, 0);
    lv_obj_t *item = box(page, 19, middle - ROW_HEIGHT / 2, width, ROW_HEIGHT, CLEAR, 14);
    lv_obj_t *badge = box(item, 10, 18, 44, 44, FOAM, 13);
    icon(badge, 22, 22, symbol, SEA);
    label(item, 72, 40, 120, title, &desk_font_ui, INK);
    return item;
}

static lv_obj_t *detail(lv_obj_t *item, int end, bool arrow)
{
    if (arrow) icon(item, end + 26, 40, ICO_CHEVRON_RIGHT, MUTED);
    lv_obj_t *value = label(item, 201, 40, end - 201, "", &desk_font_music, MUTED);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
    return value;
}

static void connection_rows(lv_obj_t *page)
{
    lv_obj_t *item = row(page, 0, ICO_WIFI, "Wi-Fi", 530);
    settings.network = detail(item, 482, true);
    tap(item, panel_click, PANEL_WIFI);
    settings.wifi = radio_toggle_create(page, ROW_SWITCH, ROW_FIRST, RADIO_WIFI);
    item = row(page, 1, ICO_BLUETOOTH, "蓝牙", 530);
    settings.audio = detail(item, 482, true);
    tap(item, panel_click, PANEL_BLUETOOTH);
    settings.bt = radio_toggle_create(page, ROW_SWITCH, ROW_FIRST + ROW_STEP, RADIO_BLE);
    item = row(page, 2, ICO_MONITOR, "电脑助手", 624);
    settings.host = detail(item, 574, true);
    tap(item, page_click, DESK_COMPUTER);
    settings.connection = label(page, 91, 361, 543, "", &desk_font_ui, MUTED);
}

static void display_rows(lv_obj_t *page)
{
    const char *titles[] = {"夜间模式", "界面动效"};
    const char *icons[] = {ICO_MOON, ICO_WAVES};
    for (int index = 0; index < 2; ++index) {
        int left = 24 + index * 312;
        desk_action_t action = index ? DESK_TOGGLE_MOTION : DESK_TOGGLE_NIGHT;
        lv_obj_t *tile = box(page, left, 81, 304, 72, SOFT, 18);
        tap(tile, send_click, action);
        icon(tile, 35, 36, icons[index], SEA);
        label(tile, 68, 36, 132, titles[index], &desk_font_ui, INK);
        lv_obj_t *toggle = toggle_create(tile, 207, 36, action);
        if (index) settings.motion = toggle;
        else settings.night = toggle;
    }
    box(page, 88, 246, 546, 1, LINE, 0);
    box(page, 88, 330, 546, 1, LINE, 0);
    level_create(&settings.brightness, page, 29, 204, 599, DESK_SET_BRIGHTNESS);
    level_create(&settings.pc_volume, page, 29, 288, 599, DESK_SET_PC_VOLUME);
    level_create(&settings.volume, page, 29, 372, 599, DESK_SET_VOLUME);
    settings.sound_test = button(page, 515, 15, 119, 50, "试听", FOAM, SEA, send_click, DESK_TEST_SOUND);
}

static void time_rows(lv_obj_t *page)
{
    settings.time = detail(row(page, 0, ICO_CLOCK_3, "本地时间", 620), 600, false);
    tap(row(page, 1, ICO_WATCH, "12 小时制", 539), send_click, DESK_TOGGLE_FORMAT);
    settings.format = toggle_create(page, ROW_SWITCH, ROW_FIRST + ROW_STEP, DESK_TOGGLE_FORMAT);
    lv_obj_t *item = row(page, 2, ICO_MAP_PIN, "天气城市", 624);
    settings.city = detail(item, 574, true);
    tap(item, panel_click, PANEL_CITY);
    item = row(page, 3, ICO_CLOUD_SUN, "天气状态", 624);
    settings.weather = detail(item, 574, false);
    icon(item, 600, 40, ICO_REFRESH_CW, SEA);
    tap(item, send_click, DESK_REFRESH_WEATHER);
}

void settings_create(lv_obj_t *parent)
{
    settings.section = -1;
    lv_obj_t *menu = box(parent, 0, 0, 296, 438, CARD, 24);
    label(menu, 33, 40, 211, "系统设置", &desk_font_ui, INK);
    box(menu, 31, 74, 234, 1, LINE, 0);
    for (int index = 0; index < SECTION_COUNT; ++index) {
        lv_obj_t *tab = box(menu, 16, 90 + index * 81, 264, 66, CARD, 16);
        tap(tab, section_click, index);
        settings.tabs[index] = tab;
        settings.icons[index] = icon(tab, 36, 33, glyphs[index], MUTED);
        settings.names[index] = label(tab, 70, 33, 182, names[index], &desk_font_ui, MUTED);
        settings.pages[index] = box(parent, 312, 0, 664, 438, CARD, 24);
        label(settings.pages[index], 31, 40, 260, names[index], &desk_font_ui, INK);
        box(settings.pages[index], 30, 74, 604, 1, LINE, 0);
    }
    connection_rows(settings.pages[CONNECTIONS]);
    display_rows(settings.pages[DISPLAY]);
    time_rows(settings.pages[TIME]);
    lv_obj_t *about = settings.pages[ABOUT];
    text(detail(row(about, 0, ICO_WAVES, "系统名称", 620), 600, false), "Glance  ·  余光");
    text(detail(row(about, 1, ICO_CPU, "目标主控", 620), 600, false), "ESP32-P4");
    text(detail(row(about, 2, ICO_MONITOR, "屏幕规格", 620), 600, false), "7 英寸  /  1024 × 600");
    settings.framework = detail(row(about, 3, ICO_LAYERS, "界面框架", 620), 600, false);
    select_section(CONNECTIONS);
}

void settings_update(void)
{
    select_section(settings.section);
    const radio_state_t *wifi = &desk.radios[RADIO_WIFI], *ble = &desk.radios[RADIO_BLE];
    toggle_update(settings.wifi, wifi->enabled);
    toggle_update(settings.bt, ble->enabled);
    lv_obj_set_state(lv_obj_get_parent(settings.wifi), LV_STATE_DISABLED,
                     wifi->phase == RADIO_UNAVAILABLE || wifi->phase == RADIO_STARTING);
    lv_obj_set_state(lv_obj_get_parent(settings.bt), LV_STATE_DISABLED,
                     ble->phase == RADIO_UNAVAILABLE || ble->phase == RADIO_STARTING);
    char framework[48];
    snprintf(framework, sizeof(framework), "LVGL %d.%d.%d", LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
    text(settings.framework, framework);
    lv_obj_set_flag(settings.sound_test, LV_OBJ_FLAG_HIDDEN, !desk.audio_available);
    toggle_update(settings.format, desk.twelve_hour);
    toggle_update(settings.motion, desk.motion);
    toggle_update(settings.night, desk.night);
    level_update(&settings.brightness);
    level_update(&settings.volume);
    level_update(&settings.pc_volume);
    text(settings.network, radio_caption(wifi));
    text(settings.audio, radio_caption(ble));
    text(settings.host, desk.connected ? "已连接" : "离线");
    text(settings.connection, desk.connected ? "电脑已连接，可同步播放状态与系统用量" : "用数据线连接电脑，启动电脑助手后自动连接");
    char value[160];
    snprintf(value, sizeof(value), "%s%s", desk.city == 3 && desk.location[0] && strcmp(desk.location, "自动定位") ? "自动 · " : "", weather_city());
    text(settings.city, value);
    snprintf(value, sizeof(value), "%s%s  %s", desk.weather_cached ? "缓存 · " : "",
             weather_description(), desk.weather == DESK_NO_WEATHER ? "" : desk.updated);
    text(settings.weather, value);
    lv_obj_set_state(lv_obj_get_parent(settings.weather), LV_STATE_DISABLED, !wifi->connected);
    snprintf(value, sizeof(value), "%s %s  ·  %s", desk.clock, desk.period,
             strcmp(desk.clock, "--:--") == 0 ? "未校时" : desk.clock_estimated ? "近似时间" : "已校时");
    text(settings.time, value);
}
