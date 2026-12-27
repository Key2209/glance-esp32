#include "components.h"
#include <stdio.h>
#include <string.h>

static struct {
    panel_t kind, parent;
    lv_obj_t *shade, *body, *state, *rows[4], *values[4];
    lv_obj_t *confirm, *canvas;
    uint16_t *pixels;
} panel;

bool desk_ui_modal(void)
{
    return panel.kind != PANEL_NONE;
}

bool panel_is_quick(void)
{
    return panel.kind == PANEL_QUICK;
}

bool panel_is_dropdown(void)
{
    return panel.kind == PANEL_DROPDOWN;
}

bool panel_blocks_scene(void)
{
    return desk_ui_modal() && !panel_is_dropdown();
}

static void show_panel(panel_t kind, panel_t parent);

static void destroy_panel(void)
{
    if (!desk_ui_modal()) return;
    bool stop_screen = panel.kind == PANEL_SCREEN && desk.screen_source != SCREEN_LOCAL;
    if (panel.kind == PANEL_WIFI || panel.kind == PANEL_BLUETOOTH) wireless_close();
    lv_obj_delete(panel.shade);
    lv_free(panel.pixels);
    panel.pixels = NULL;
    panel.kind = panel.parent = PANEL_NONE;
    if (stop_screen) send_action(DESK_SELECT_SCREEN, SCREEN_LOCAL);
}

void panel_close(void)
{
    destroy_panel();
    sync_scene();
}

void panel_push(panel_t kind)
{
    panel_t parent = panel.kind;
    destroy_panel();
    show_panel(kind, parent);
}

void panel_back(void)
{
    if (panel.kind == PANEL_DESKTOP && desktop_back()) return;
    if ((panel.kind == PANEL_WIFI || panel.kind == PANEL_BLUETOOTH) && wireless_back()) return;
    panel_t parent = panel.parent;
    if (parent == PANEL_NONE) panel_close();
    else {
        destroy_panel();
        panel_open(parent);
    }
}

static void go_back(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_back();
}

static void back_arrow(lv_event_t *event)
{
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_target(event), &area);
    lv_layer_t *layer = lv_event_get_layer(event);
    int left = area.x1 + 20, middle = area.y1 + 26;
    draw_line(layer, left + 10, middle - 11, left, middle, 3, SEA, LV_OPA_COVER);
    draw_line(layer, left, middle, left + 10, middle + 11, 3, SEA, LV_OPA_COVER);
}

static void dismiss(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_close();
}

void desk_ui_screen(void)
{
    if (desk.screen_sources) panel_open(PANEL_SCREEN);
}

static void select_screen(lv_event_t *event)
{
    send_action(DESK_SELECT_SCREEN, (int)(intptr_t)lv_event_get_user_data(event));
}

static void screen_create(void)
{
    panel.canvas = NULL;
    panel.pixels = NULL;
    const char *titles[] = {"画面预览", "扩展桌面"};
    const char *details[] = {"接收电脑发送的画面", "在电脑上选择扩展显示"};
    for (int index = 0; index < 2; ++index) {
        int mode = index ? SCREEN_VENDOR : SCREEN_SERIAL;
        lv_obj_t *row = box(panel.body, 28, 87 + index * 100, 544, 86, SOFT, 20);
        panel.rows[index] = row;
        tap(row, select_screen, mode);
        icon(row, 40, 43, index ? ICO_LAYERS : ICO_MONITOR, SEA);
        label(row, 78, 28, 410, titles[index], &desk_font_ui, INK);
        label(row, 78, 60, 410, details[index], &desk_font_small, MUTED);
        icon(row, 506, 43, ICO_CHEVRON_RIGHT, SEA);
        lv_obj_set_state(row, LV_STATE_DISABLED, !(desk.screen_sources & mode));
    }
    panel.state = label(panel.body, 32, 313, 540, "", &desk_font_ui, SEA);
    label(panel.body, 32, 350, 540, "长按画面退出  ·  断开后可重新连接", &desk_font_small, MUTED);
}

static void screen_update(void)
{
    for (int index = 0; index < 2; ++index)
        background(panel.rows[index], desk.screen_source == (index ? SCREEN_VENDOR : SCREEN_SERIAL) ? FOAM : SOFT);
    text(panel.state, desk.screen_phase == SCREEN_ERROR ? "无法启动，请重试" :
         desk.screen_source == SCREEN_LOCAL ? "请选择显示方式" :
         desk.screen_phase == SCREEN_LIVE ? "正在显示" : "等待电脑画面");
}

void desk_ui_frame(const uint16_t *pixels)
{
    if (!pixels || panel.kind != PANEL_SCREEN || desk.screen_source == SCREEN_LOCAL) return;
    if (!panel.canvas) {
        panel.pixels = lv_malloc((size_t)SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(*panel.pixels));
        if (!panel.pixels) return;
        lv_obj_t *surface = box(panel.shade, 0, 0, DESK_WIDTH, DESK_HEIGHT, CLEAR, 0);
        lv_obj_set_style_bg_color(surface, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(surface, LV_OPA_COVER, 0);
        lv_obj_add_flag(surface, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(surface, dismiss, LV_EVENT_LONG_PRESSED, NULL);
        panel.canvas = lv_canvas_create(surface);
        lv_obj_remove_flag(panel.canvas, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_pos(panel.canvas, (DESK_WIDTH - SCREEN_WIDTH) / 2, (DESK_HEIGHT - SCREEN_HEIGHT) / 2);
        lv_canvas_set_buffer(panel.canvas, panel.pixels, SCREEN_WIDTH, SCREEN_HEIGHT, LV_COLOR_FORMAT_RGB565);
    }
    memcpy(panel.pixels, pixels, (size_t)SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(*panel.pixels));
    lv_obj_invalidate(panel.canvas);
}

void panel_click(lv_event_t *event)
{
    panel_open((panel_t)(intptr_t)lv_event_get_user_data(event));
}

static void choose(lv_event_t *event)
{
    int index = (int)(intptr_t)lv_event_get_user_data(event);
    send_action(DESK_SET_CITY, index);
    panel_back();
}

static void choices_create(void)
{
    label(panel.body, 33, 100, 530, "自动定位使用当前网络的所在地", &desk_font_ui, MUTED);
    for (int index = 0; index < 4; ++index) {
        lv_obj_t *row = box(panel.body, 26, 139 + ((index + 1) % 4) * 81, 548, 69, SOFT, 19);
        tap(row, choose, index);
        panel.rows[index] = row;
        icon(row, 36, 35, ICO_MAP_PIN, SEA);
        label(row, 72, 35, 309, cities[index], &desk_font_ui, INK);
        panel.values[index] = label(row, 416, 35, 109, "", &desk_font_small, SEA);
        lv_obj_set_style_text_align(panel.values[index], LV_TEXT_ALIGN_RIGHT, 0);
    }
}

static void choices_update(void)
{
    for (int index = 0; index < 4; ++index) {
        bool active = index == desk.city;
        background(panel.rows[index], active ? FOAM : SOFT);
        text(panel.values[index], active ? "已选中" : "");
    }
}

static void choose_city(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_push(PANEL_CITY);
}

static void weather_create(void)
{
    panel.values[0] = label(panel.body, 36, 115, 325, "", &desk_font_music, SEA);
    panel.values[1] = label(panel.body, 36, 158, 335, "", &desk_font_music, INK);
    panel.values[2] = label(panel.body, 352, 133, 148, "", &desk_font_title, INK);
    lv_obj_set_style_text_align(panel.values[2], LV_TEXT_ALIGN_RIGHT, 0);
    box(panel.body, 36, 199, 465, 1, LINE, 0);
    panel.state = label(panel.body, 36, 235, 470, "", &desk_font_ui, MUTED);
    button(panel.body, 36, 275, 202, 53, "选择城市", SOFT, INK, choose_city, 0);
    panel.confirm = button(panel.body, 299, 275, 202, 53, "刷新天气", NAV, NAV_TEXT, send_click, DESK_REFRESH_WEATHER);
}

static void weather_update(void)
{
    bool empty = desk.weather == DESK_NO_WEATHER;
    bool online = desk.radios[RADIO_WIFI].connected;
    char value[160];
    snprintf(value, sizeof(value), "%s%s", desk.city == 3 && strcmp(weather_city(), "自动定位") ? "自动 · " : "", weather_city());
    text(panel.values[0], value);
    text(panel.values[1], weather_description());
    snprintf(value, sizeof(value), "%d°", desk.temperature_c);
    text(panel.values[2], empty ? "" : value);
    snprintf(value, sizeof(value), "%s  ·  %s", desk.weather_cached ? "缓存天气" : "上次更新", desk.updated);
    text(panel.state, empty ? (online ? desk.date : "请连接 Wi-Fi 获取天气") : value);
    lv_obj_set_state(panel.confirm, LV_STATE_DISABLED, !online);
}

void panel_update(void)
{
    switch (panel.kind) {
        case PANEL_DESKTOP: desktop_update(); break;
        case PANEL_SCREEN: screen_update(); break;
        case PANEL_QUICK: quick_update(); break;
        case PANEL_DROPDOWN: dropdown_update(); break;
        case PANEL_WIFI:
        case PANEL_BLUETOOTH: wireless_update(); break;
        case PANEL_CITY: choices_update(); break;
        case PANEL_WEATHER: weather_update(); break;
        default: break;
    }
}

void panel_open(panel_t kind)
{
    show_panel(kind, PANEL_NONE);
}

static void show_panel(panel_t kind, panel_t parent)
{
    if (desk_ui_modal() || kind == PANEL_NONE) return;
    static const char *const titles[] = {"", "控制中心", "天气详情", "Wi-Fi", "蓝牙", "天气城市", "扩展屏幕", "", "电脑控制"};
    bool wireless = kind == PANEL_WIFI || kind == PANEL_BLUETOOTH;
    bool quick = kind == PANEL_QUICK;
    int width = wireless ? 760 : quick ? 688 : kind == PANEL_CITY || kind == PANEL_SCREEN ? 600 : 540;
    int height = wireless ? 528 : quick ? 568 : kind == PANEL_CITY ? 478 : kind == PANEL_SCREEN ? 390 : 360;
    if (kind == PANEL_DESKTOP) {
        width = 720;
        height = 536;
    }
    panel.kind = kind;
    panel.parent = parent;
    panel.shade = box(lv_screen_active(), 0, 0, DESK_WIDTH, DESK_HEIGHT, quick ? PAPER : CLEAR, 0);
    if (!quick && kind != PANEL_DROPDOWN) {
        lv_obj_set_style_bg_color(panel.shade, lv_color_hex(0x0F1625), 0);
        lv_obj_set_style_bg_opa(panel.shade, LV_OPA_50, 0);
    }
    lv_obj_add_flag(panel.shade, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panel.shade, dismiss, LV_EVENT_CLICKED, NULL);
    if (kind == PANEL_DROPDOWN) {
        dropdown_create(panel.shade);
        panel_update();
        sync_scene();
        return;
    }
    panel.body = box(panel.shade, quick ? DESK_WIDTH - width - 16 : (DESK_WIDTH - width) / 2,
                     (DESK_HEIGHT - height) / 2, width, height, quick ? PAPER : CARD, 32);
    lv_obj_add_flag(panel.body, LV_OBJ_FLAG_CLICKABLE);
    if (!quick) {
        bool back = wireless || parent != PANEL_NONE;
        if (back) {
            lv_obj_t *previous = button(panel.body, 22, 17, 54, 54, NULL, FOAM, SEA, go_back, 0);
            lv_obj_add_event_cb(previous, back_arrow, LV_EVENT_DRAW_MAIN, NULL);
        }
        label(panel.body, back ? 91 : 34, 44, 316, titles[kind], &desk_font_ui, INK);
    }
    lv_obj_t *close = button(panel.body, width - 74, quick ? 9 : 17, 54, 54, NULL,
                             quick ? CARD : SOFT, INK, dismiss, 0);
    icon(close, 27, 27, ICO_X, INK);
    if (quick) quick_create(panel.body);
    else if (kind == PANEL_DESKTOP) desktop_create(panel.body);
    else if (kind == PANEL_SCREEN) screen_create();
    else if (wireless) wireless_create(panel.body, kind == PANEL_WIFI ? RADIO_WIFI : RADIO_BLE);
    else if (kind == PANEL_CITY) choices_create();
    else if (kind == PANEL_WEATHER) weather_create();
    panel_update();
    sync_scene();
}
