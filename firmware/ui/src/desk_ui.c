#include "components.h"
#include <stdio.h>

desk_model_t desk;
const char *const cities[] = {"上海", "杭州", "深圳", "自动定位"};
const char *weather_city(void)
{
    return desk.location[0] ? desk.location : cities[LV_CLAMP(0, desk.city, 3)];
}

const char *weather_description(void)
{
    if (desk.weather_summary[0]) return desk.weather_summary;
    if (desk.weather == DESK_NO_WEATHER) return "暂无天气";
    return desk.weather == DESK_RAIN ? "雨" : "晴";
}
static const char *const titles[] = {"桌面", "电脑", "音乐", "设置"};
static const char *const symbols[] = {ICO_HOUSE, ICO_MONITOR, ICO_MUSIC_2, ICO_SETTINGS};
static struct {
    lv_obj_t *pages[DESK_PAGE_COUNT], *tabs[DESK_PAGE_COUNT], *names[DESK_PAGE_COUNT], *symbols[DESK_PAGE_COUNT];
    lv_obj_t *clock, *pc, *pc_icon, *wifi, *bluetooth, *dim;
    desk_page_t page;
    desk_action_cb_t callback;
    desk_radio_cb_t radio;
    desk_game_cb_t game;
    void *context;
} shell;

void desk_ui_set_game_launcher(desk_game_cb_t callback)
{
    shell.game = callback;
}

desk_game_result_t launch_game(desk_game_mode_t mode)
{
    return shell.game ? shell.game(mode, shell.context) : DESK_GAME_MISSING;
}

bool send_radio(const radio_request_t *request)
{
    return shell.radio && shell.radio(request, shell.context);
}

void send_action(desk_action_t action, int value)
{
    if (shell.callback) shell.callback(action, value, shell.context);
}

void send_click(lv_event_t *event)
{
    send_action((desk_action_t)(intptr_t)lv_event_get_user_data(event), 0);
}

void page_click(lv_event_t *event)
{
    desk_ui_show((desk_page_t)(intptr_t)lv_event_get_user_data(event));
}

void sync_scene(void)
{
    music_visible(shell.page == DESK_MUSIC && !panel_blocks_scene());
    home_animate(shell.page == DESK_HOME && !desk_ui_modal() && desk.motion && desk.weather != DESK_NO_WEATHER);
}

static void page_position(void *object, int32_t offset)
{
    lv_obj_set_y(object, offset);
}

static void paint_nav(void)
{
    for (int index = 0; index < DESK_PAGE_COUNT; ++index) {
        bool active = index == (int)shell.page;
        background(shell.tabs[index], active ? FOAM : CARD);
        foreground(shell.names[index], active ? SEA : MUTED);
        foreground(shell.symbols[index], active ? SEA : MUTED);
    }
}

void desk_ui_show(desk_page_t page)
{
    if ((unsigned)page >= DESK_PAGE_COUNT || desk_ui_modal() || page == shell.page) return;
    if (shell.page == DESK_MUSIC) music_close();
    shell.page = page;
    lv_obj_set_flag(shell.clock, LV_OBJ_FLAG_HIDDEN, page == DESK_HOME);
    for (int index = 0; index < DESK_PAGE_COUNT; ++index) {
        lv_anim_delete(shell.pages[index], page_position);
        lv_obj_set_y(shell.pages[index], 0);
        lv_obj_set_flag(shell.pages[index], LV_OBJ_FLAG_HIDDEN, index != (int)page);
    }
    paint_nav();
    pc_visible(page == DESK_COMPUTER);
    if (page == DESK_HOME && desk.clock[0]) home_update();
    if (page == DESK_MUSIC) music_open();
    else if (desk.motion) {
        lv_anim_t animation;
        lv_anim_init(&animation);
        lv_anim_set_var(&animation, shell.pages[page]);
        lv_anim_set_exec_cb(&animation, page_position);
        lv_anim_set_values(&animation, 12, 0);
        lv_anim_set_duration(&animation, 190);
        lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
        lv_anim_start(&animation);
    }
    sync_scene();
}

void desk_ui_back(void)
{
    if (desk_ui_modal()) panel_back();
    else if (shell.page == DESK_MUSIC && music_back()) return;
    else desk_ui_show(DESK_HOME);
}

void desk_ui_quick(void)
{
    if (panel_is_quick()) panel_close();
    else if (!desk_ui_modal()) panel_open(PANEL_QUICK);
}

void desk_ui_wireless(radio_kind_t kind)
{
    panel_open(kind == RADIO_WIFI ? PANEL_WIFI : PANEL_BLUETOOTH);
}

static void edge_swipe(lv_event_t *event)
{
    enum { IDLE, OPEN_DROPDOWN, CLOSE_PANEL };
    static lv_point_t start;
    static int gesture;
    static bool consume_click;
    lv_indev_t *input = lv_event_get_target(event);
    lv_point_t point;
    lv_indev_get_point(input, &point);
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_CLICKED) {
        if (consume_click) lv_indev_stop_processing(input);
        consume_click = false;
        return;
    }
    if (code == LV_EVENT_PRESSED) {
        consume_click = false;
        start = point;
        bool can_close = (panel_is_quick() && start.y >= DESK_HEIGHT - 40) ||
                         (panel_is_dropdown() && start.y >= 286);
        gesture = !desk_ui_modal() && start.y < 70 ? OPEN_DROPDOWN : can_close ? CLOSE_PANEL : IDLE;
        return;
    }
    if (gesture == IDLE) return;
    int travel = gesture == OPEN_DROPDOWN ? point.y - start.y : start.y - point.y;
    int across = LV_ABS(point.x - start.x);
    if (travel >= 44 && travel > across) {
        bool opening = gesture == OPEN_DROPDOWN;
        gesture = IDLE;
        if (code == LV_EVENT_RELEASED) consume_click = true;
        else lv_indev_wait_release(input);
        if (opening && !desk_ui_modal()) panel_open(PANEL_DROPDOWN);
        else if (!opening && (panel_is_quick() || panel_is_dropdown())) panel_close();
    } else if (code == LV_EVENT_RELEASED || across > 40 || travel < -16) {
        gesture = IDLE;
    }
}

static void header(lv_obj_t *screen)
{
    image(screen, 29, 16, &desk_tide);
    label(screen, 81, 33, 147, "Glance", &desk_font_bold, INK);
    box(screen, 477, 12, 70, 5, SWITCH_OFF, 3);
    shell.clock = label(screen, 240, 34, 195, "", &desk_font_ui, MUTED);
    lv_obj_t *host = button(screen, 586, 8, 132, 52, NULL, CLEAR, INK, page_click, DESK_COMPUTER);
    shell.pc_icon = icon(host, 21, 26, ICO_MONITOR_CHECK, SEA);
    shell.pc = label(host, 44, 26, 88, "", &desk_font_small, INK);
    lv_obj_t *radios = button(screen, 723, 8, 106, 52, NULL, CLEAR, INK, panel_click, PANEL_DROPDOWN);
    shell.wifi = icon(radios, 26, 26, ICO_WIFI, INK);
    shell.bluetooth = icon(radios, 79, 26, ICO_BLUETOOTH, INK);
    box(screen, 716, 24, 2, 21, LINE, 1);
    lv_obj_t *quick = button(screen, 849, 10, 151, 48, NULL, CARD, INK, panel_click, PANEL_QUICK);
    icon(quick, 29, 24, ICO_SLIDERS_HORIZONTAL, SEA);
    label(quick, 51, 24, 96, "控制中心", &desk_font_ui, INK);
}

void desk_ui_init(lv_obj_t *screen, lv_indev_t *pointer, desk_action_cb_t on_action,
                  desk_radio_cb_t on_radio, void *context)
{
    shell.callback = on_action;
    shell.radio = on_radio;
    shell.context = context;
    lv_indev_add_event_cb(pointer, edge_swipe, LV_EVENT_PRESSED, NULL);
    lv_indev_add_event_cb(pointer, edge_swipe, LV_EVENT_GESTURE, NULL);
    lv_indev_add_event_cb(pointer, edge_swipe, LV_EVENT_RELEASED, NULL);
    lv_indev_add_event_cb(pointer, edge_swipe, LV_EVENT_CLICKED, NULL);
    shell.page = DESK_PAGE_COUNT;
    theme(false);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *root = box(screen, 0, 0, DESK_WIDTH, DESK_HEIGHT, PAPER, 0);
    header(root);
    lv_obj_t *viewport = box(root, 24, 69, 976, 444, CLEAR, 0);
    lv_obj_t *dock = box(root, 24, 519, 976, 73, CARD, 36);
    for (int index = 0; index < DESK_PAGE_COUNT; ++index) {
        shell.pages[index] = box(viewport, 0, 0, 976, 438, CLEAR, 0);
        lv_obj_t *tab = button(dock, 8 + 242 * index, 7, 234, 59, NULL, CARD, INK, page_click, index);
        shell.tabs[index] = tab;
        shell.symbols[index] = icon(tab, 90, 29, symbols[index], MUTED);
        shell.names[index] = label(tab, 116, 29, 72, titles[index], &desk_font_ui, MUTED);
    }
    home_create(shell.pages[DESK_HOME]);
    pc_create(shell.pages[DESK_COMPUTER]);
    music_create(shell.pages[DESK_MUSIC]);
    settings_create(shell.pages[DESK_SETTINGS]);
    shell.dim = box(lv_layer_top(), 0, 0, DESK_WIDTH, DESK_HEIGHT, CLEAR, 0);
    lv_obj_set_style_bg_color(shell.dim, lv_color_black(), 0);
    lv_obj_add_flag(shell.dim, LV_OBJ_FLAG_HIDDEN);
    desk_ui_show(DESK_HOME);
}

void desk_ui_update(const desk_model_t *model)
{
    const bool refresh_theme = desk.night != model->night;
    const bool brightness_change = desk.brightness != model->brightness;
    desk = *model;
    if (refresh_theme) {
        theme(desk.night);
        paint_nav();
    }
    if (brightness_change) {
        lv_obj_set_flag(shell.dim, LV_OBJ_FLAG_HIDDEN, desk.hardware_backlight || desk.brightness >= 100);
        lv_obj_set_style_bg_opa(shell.dim, (100 - desk.brightness) * 2, 0);
    }
    char stamp[32];
    snprintf(stamp, sizeof(stamp), "%s%s %s", desk.clock_estimated ? "约 " : "", desk.clock, desk.period);
    text(shell.clock, stamp);
    text(shell.pc, desk.connected ? "电脑在线" : "电脑离线");
    text(shell.pc_icon, desk.connected ? ICO_MONITOR_CHECK : ICO_MONITOR_OFF);
    foreground(shell.pc_icon, desk.connected ? SEA : MUTED);
    const radio_state_t *wifi = &desk.radios[RADIO_WIFI], *ble = &desk.radios[RADIO_BLE];
    text(shell.wifi, wifi->enabled ? ICO_WIFI : ICO_WIFI_OFF);
    foreground(shell.wifi, wifi->connected ? SEA : wifi->enabled ? ORANGE : MUTED);
    text(shell.bluetooth, !ble->enabled ? ICO_BLUETOOTH_OFF : ble->connected ? ICO_BLUETOOTH_CONNECTED : ICO_BLUETOOTH);
    foreground(shell.bluetooth, ble->enabled ? SEA : MUTED);
    if (shell.page == DESK_HOME) home_update();
    pc_update();
    music_update();
    settings_update();
    panel_update();
    sync_scene();
}
