#include "components.h"
#include <stdio.h>
#include <string.h>

enum { ROW_COUNT = 4 };
static struct {
    radio_kind_t kind;
    int page;
    lv_obj_t *body, *toggle, *status, *scan, *leave, *empty, *prev, *next, *page_number;
    lv_obj_t *rows[ROW_COUNT], *names[ROW_COUNT], *levels[ROW_COUNT], *actions[ROW_COUNT];
    lv_obj_t *form, *prompt, *password, *forget, *confirm, *saved;
    char forget_ssid[RADIO_NAME_SIZE];
    radio_peer_t selected;
} view;

const char *radio_caption(const radio_state_t *state)
{
    switch (state->phase) {
        case RADIO_UNAVAILABLE: return "不可用";
        case RADIO_STARTING: return "正在开启…";
        case RADIO_SCANNING: return "正在扫描…";
        case RADIO_CONNECTING: return "正在连接…";
        case RADIO_RETRY: return "正在重连…";
        case RADIO_FAILED: return "操作失败，请重试";
        case RADIO_AUTH_FAILED: return "认证失败，请检查密码";
        default: return !state->enabled ? "已关闭" : state->connected ? state->current.name : "已开启 · 未连接";
    }
}

void radio_toggle_click(lv_event_t *event)
{
    radio_kind_t kind = (radio_kind_t)(intptr_t)lv_event_get_user_data(event);
    const radio_state_t *state = &desk.radios[kind];
    if (state->phase == RADIO_UNAVAILABLE || state->phase == RADIO_STARTING) return;
    radio_request_t request = {.kind = kind, .op = state->enabled ? RADIO_DISABLE : RADIO_ENABLE};
    send_radio(&request);
}

static void operate(lv_event_t *event)
{
    radio_op_t operation = (radio_op_t)(intptr_t)lv_event_get_user_data(event);
    radio_request_t request = {.kind = view.kind, .op = operation};
    if (operation == RADIO_SCAN) view.page = 0;
    if (!send_radio(&request)) text(view.status, "系统忙，请稍后重试");
}

static void change_page(lv_event_t *event)
{
    view.page += (int)(intptr_t)lv_event_get_user_data(event);
    wireless_update();
}

static void hide_form(void)
{
    if (view.form) {
        lv_textarea_set_text(view.password, "");
        lv_obj_add_flag(view.form, LV_OBJ_FLAG_HIDDEN);
    }
}

static void cancel(lv_event_t *event)
{
    (void)event;
    hide_form();
}

static void join(lv_event_t *event)
{
    (void)event;
    radio_request_t request = {.kind = view.kind, .op = RADIO_JOIN, .peer = view.selected};
    if (view.selected.secured) {
        const char *password = lv_textarea_get_text(view.password);
        size_t length = strlen(password);
        if (length < 8 || length >= RADIO_KEY_SIZE) {
            text(view.prompt, "请输入 8 至 63 字节密码");
            return;
        }
        memcpy(request.password, password, length);
    }
    bool accepted = send_radio(&request);
    volatile char *secret = request.password;
    for (size_t index = 0; index < sizeof(request.password); ++index) secret[index] = 0;
    if (accepted) hide_form();
    else text(view.selected.secured ? view.prompt : view.status, "系统忙，请稍后重试");
}

static void password_form(void)
{
    view.form = box(view.body, 14, 78, 732, 435, CARD, 24);
    lv_obj_add_flag(view.form, LV_OBJ_FLAG_CLICKABLE);
    view.prompt = label(view.form, 20, 30, 427, "", &desk_font_music, INK);
    button(view.form, 480, 4, 106, 52, "取消", SOFT, INK, cancel, 0);
    button(view.form, 596, 4, 116, 52, "连接", NAV, NAV_TEXT, join, 0);
    view.password = lv_textarea_create(view.form);
    lv_obj_set_pos(view.password, 20, 68);
    lv_obj_set_size(view.password, 692, 59);
    lv_obj_set_style_text_font(view.password, &lv_font_montserrat_24, 0);
    lv_textarea_set_one_line(view.password, true);
    lv_textarea_set_password_mode(view.password, true);
    lv_textarea_set_password_show_time(view.password, 0);
    lv_textarea_set_password_bullet(view.password, "*");
    lv_textarea_set_max_length(view.password, RADIO_KEY_SIZE - 1);
    lv_obj_t *keyboard = lv_keyboard_create(view.form);
    lv_obj_set_size(keyboard, 714, 290);
    lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_style_text_font(keyboard, &lv_font_montserrat_24, LV_PART_ITEMS);
    lv_keyboard_set_textarea(keyboard, view.password);
    lv_obj_add_event_cb(view.password, join, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(view.password, cancel, LV_EVENT_CANCEL, NULL);
}

static bool known_network(const radio_peer_t *peer)
{
    const radio_state_t *wifi = &desk.radios[RADIO_WIFI];
    return view.kind == RADIO_WIFI && desk.wifi_saved && peer->secured &&
           wifi->phase != RADIO_AUTH_FAILED && !strcmp(desk.saved_ssid, peer->name);
}

static void forget_choice(lv_event_t *event)
{
    int choice = (int)(intptr_t)lv_event_get_user_data(event);
    if (choice == 1) {
        memcpy(view.forget_ssid, desk.saved_ssid, sizeof(view.forget_ssid));
        text(view.saved, view.forget_ssid);
        lv_obj_remove_flag(view.confirm, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_add_flag(view.confirm, LV_OBJ_FLAG_HIDDEN);
    if (choice == 2 && desk.wifi_saved && !strcmp(view.forget_ssid, desk.saved_ssid))
        send_action(DESK_FORGET_WIFI, 0);
}

static void forget_create(lv_obj_t *body)
{
    view.forget = button(body, 192, 454, 168, 52, "忘记网络", SOFT, INK, forget_choice, 1);
    view.confirm = box(body, 14, 78, 732, 435, CARD, 24);
    lv_obj_add_flag(view.confirm, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    view.saved = label(view.confirm, 40, 112, 652, "", &desk_font_music, INK);
    lv_obj_set_style_text_align(view.saved, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *note = label(view.confirm, 40, 180, 652, "忘记后，再次连接需要重新输入密码", &desk_font_ui, MUTED);
    lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_CENTER, 0);
    button(view.confirm, 129, 251, 222, 58, "取消", SOFT, INK, forget_choice, 0);
    button(view.confirm, 381, 251, 222, 58, "忘记网络", PEACH, INK, forget_choice, 2);
}

static void choose_peer(lv_event_t *event)
{
    const radio_state_t *state = &desk.radios[view.kind];
    int index = view.page * ROW_COUNT + (int)(intptr_t)lv_event_get_user_data(event);
    if ((unsigned)index >= state->count || state->connected) return;
    view.selected = state->peers[index];
    if (known_network(&view.selected)) {
        radio_request_t request = {.kind = RADIO_WIFI, .op = RADIO_JOIN, .peer = view.selected};
        if (!send_radio(&request)) text(view.status, "系统忙，请稍后重试");
        return;
    }
    if (!view.selected.secured) {
        join(event);
        return;
    }
    if (!view.form) password_form();
    lv_obj_remove_flag(view.form, LV_OBJ_FLAG_HIDDEN);
    char prompt[88];
    snprintf(prompt, sizeof(prompt), "输入密码  ·  %s", view.selected.name);
    text(view.prompt, prompt);
}

void wireless_create(lv_obj_t *body, radio_kind_t kind)
{
    memset(&view, 0, sizeof(view));
    view.body = body;
    view.kind = kind;
    view.toggle = radio_toggle_create(body, 580, 43, kind);
    view.status = label(body, 36, 106, 535, "", &desk_font_music, MUTED);
    view.leave = button(body, 588, 81, 138, 48, "断开连接", PEACH, INK, operate, RADIO_LEAVE);
    view.empty = label(body, 60, 285, 640, "", &desk_font_ui, MUTED);
    lv_obj_set_style_text_align(view.empty, LV_TEXT_ALIGN_CENTER, 0);
    for (int index = 0; index < ROW_COUNT; ++index) {
        lv_obj_t *row = box(body, 30, 144 + 74 * index, 700, 64, SOFT, 18);
        view.rows[index] = row;
        tap(row, choose_peer, index);
        icon(row, 37, 32, kind == RADIO_WIFI ? ICO_WIFI : ICO_BLUETOOTH, SEA);
        view.names[index] = label(row, 72, 32, 368, "", &desk_font_music, INK);
        view.levels[index] = label(row, 448, 32, 105, "", &desk_font_small, MUTED);
        view.actions[index] = label(row, 552, 32, 124, "", &desk_font_small, SEA);
        lv_obj_set_style_text_align(view.actions[index], LV_TEXT_ALIGN_RIGHT, 0);
    }
    view.scan = button(body, 30, 454, 153, 52, "重新扫描", NAV, NAV_TEXT, operate, RADIO_SCAN);
    view.prev = button(body, 394, 454, 105, 52, "上一页", SOFT, INK, change_page, -1);
    view.page_number = label(body, 499, 480, 125, "", &desk_font_small, MUTED);
    lv_obj_set_style_text_align(view.page_number, LV_TEXT_ALIGN_CENTER, 0);
    view.next = button(body, 624, 454, 105, 52, "下一页", SOFT, INK, change_page, 1);
    if (kind == RADIO_WIFI) forget_create(body);
}

void wireless_update(void)
{
    const radio_state_t *state = &desk.radios[view.kind];
    bool wifi = view.kind == RADIO_WIFI;
    bool busy = state->phase == RADIO_CONNECTING || state->phase == RADIO_SCANNING ||
                state->phase == RADIO_STARTING;
    if (wifi) {
        lv_obj_set_flag(view.forget, LV_OBJ_FLAG_HIDDEN, !desk.wifi_saved);
        lv_obj_set_state(view.forget, LV_STATE_DISABLED, busy);
        if (!desk.wifi_saved || strcmp(desk.saved_ssid, view.forget_ssid))
            lv_obj_add_flag(view.confirm, LV_OBJ_FLAG_HIDDEN);
    }
    if (view.form && !lv_obj_has_flag(view.form, LV_OBJ_FLAG_HIDDEN) &&
        (!state->enabled || state->connected || busy)) hide_form();
    toggle_update(view.toggle, state->enabled);
    lv_obj_set_state(lv_obj_get_parent(view.toggle), LV_STATE_DISABLED,
                     state->phase == RADIO_UNAVAILABLE || state->phase == RADIO_STARTING);
    lv_obj_set_flag(view.leave, LV_OBJ_FLAG_HIDDEN, !state->connected);
    lv_obj_set_state(view.scan, LV_STATE_DISABLED, !state->enabled || busy);
    char value[120];
    if (state->connected && state->phase == RADIO_IDLE) {
        snprintf(value, sizeof(value), "已连接  ·  %.32s  ·  %.15s", state->current.name, wifi ? state->ip : "BLE");
    } else {
        snprintf(value, sizeof(value), "%s  ·  %s", wifi ? "2.4 GHz" : "低功耗蓝牙", radio_caption(state));
    }
    text(view.status, wifi && state->save_failed ? "未能保存网络" : value);
    text(view.empty, state->phase == RADIO_UNAVAILABLE ? "当前配置不支持此功能" : busy ? radio_caption(state) :
         !state->enabled ? "打开右上角开关开始扫描" : state->connected ? "已连接，点击重新扫描查看列表" :
         wifi ? "未发现可用网络" : "未发现可连接的 BLE 设备");
    lv_obj_set_flag(view.empty, LV_OBJ_FLAG_HIDDEN, state->count != 0);
    int pages = LV_MAX(1, (state->count + ROW_COUNT - 1) / ROW_COUNT);
    view.page = LV_CLAMP(0, view.page, pages - 1);
    lv_obj_set_state(view.prev, LV_STATE_DISABLED, !view.page);
    lv_obj_set_state(view.next, LV_STATE_DISABLED, view.page + 1 >= pages);
    snprintf(value, sizeof(value), "%d / %d", view.page + 1, pages);
    text(view.page_number, value);
    for (int row = 0; row < ROW_COUNT; ++row) {
        int index = view.page * ROW_COUNT + row;
        lv_obj_set_flag(view.rows[row], LV_OBJ_FLAG_HIDDEN, index >= state->count);
        if (index >= state->count) continue;
        const radio_peer_t *peer = &state->peers[index];
        bool current = state->connected && (wifi ? !strcmp(peer->name, state->current.name) :
            !memcmp(peer->address, state->current.address, 6) && peer->address_type == state->current.address_type);
        background(view.rows[row], current ? FOAM : SOFT);
        lv_obj_set_state(view.rows[row], LV_STATE_DISABLED, busy || (state->connected && !current));
        text(view.names[row], peer->name);
        snprintf(value, sizeof(value), "%d dBm", peer->rssi);
        text(view.levels[row], value);
        text(view.actions[row], current ? "已连接" : known_network(peer) ? "已保存" : peer->secured ? "输入密码" : wifi ? "开放网络" : "连接");
    }
}

bool wireless_back(void)
{
    if (view.form && !lv_obj_has_flag(view.form, LV_OBJ_FLAG_HIDDEN)) {
        hide_form();
        return true;
    }
    if (view.confirm && !lv_obj_has_flag(view.confirm, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(view.confirm, LV_OBJ_FLAG_HIDDEN);
        return true;
    }
    return false;
}

void wireless_close(void)
{
    hide_form();
    memset(&view, 0, sizeof(view));
}
