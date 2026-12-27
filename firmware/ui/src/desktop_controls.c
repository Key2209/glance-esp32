#include "components.h"
#include <string.h>

enum { OUTPUTS = 8, LEVELS = 4 };

static struct {
    lv_obj_t *main, *picker, *back, *status, *output, *device, *scenes[2], *captions[2];
    lv_obj_t *rows[OUTPUTS], *names[OUTPUTS], *current[OUTPUTS];
    level_t levels[LEVELS];
    bool choosing;
    int count;
    char devices[OUTPUTS][64];
} controls;

static bool connected(void)
{
    return desk.connected && desk.desktop.valid;
}

static bool devices_unchanged(void)
{
    if (!connected() || controls.count != desk.desktop.output_count) return false;
    for (int index = 0; index < controls.count; ++index)
        if (strcmp(controls.devices[index], desk.desktop.outputs[index])) return false;
    return true;
}

static void choose_output(lv_event_t *event)
{
    int index = (int)(intptr_t)lv_event_get_user_data(event);
    if (!controls.choosing || desk.control_pending || !devices_unchanged() || index >= controls.count) return;
    controls.choosing = false;
    if (index != desk.desktop.output) send_action(DESK_SET_OUTPUT, index);
    desktop_update();
}

void desktop_outputs(lv_event_t *event)
{
    LV_UNUSED(event);
    if (!connected() || desk.control_pending || desk.desktop.output_count < 1 ||
        desk.desktop.output_count > OUTPUTS) return;
    if (!desk_ui_modal()) panel_open(PANEL_DESKTOP);
    controls.count = desk.desktop.output_count;
    memcpy(controls.devices, desk.desktop.outputs, sizeof(controls.devices));
    controls.choosing = true;
    for (int index = 0; index < OUTPUTS; ++index) {
        lv_obj_set_flag(controls.rows[index], LV_OBJ_FLAG_HIDDEN, index >= controls.count);
        if (index < controls.count) text(controls.names[index], controls.devices[index]);
    }
    desktop_update();
}

bool desktop_back(void)
{
    if (!controls.choosing) return false;
    controls.choosing = false;
    desktop_update();
    return true;
}

static void close_picker(lv_event_t *event)
{
    LV_UNUSED(event);
    desktop_back();
}

static void run_scene(lv_event_t *event)
{
    int index = (int)(intptr_t)lv_event_get_user_data(event);
    if (connected() && !desk.control_pending && (desk.desktop.scenes & (1 << index)))
        send_action(DESK_RUN_SCENE, index);
}

void desktop_create(lv_obj_t *body)
{
    controls.choosing = false;
    controls.status = label(body, 242, 44, 390, "", &desk_font_small, MUTED);
    lv_obj_set_style_text_align(controls.status, LV_TEXT_ALIGN_RIGHT, 0);
    controls.main = box(body, 0, 76, 720, 452, CLEAR, 0);
    controls.output = box(controls.main, 24, 6, 672, 70, SOFT, 20);
    tap(controls.output, desktop_outputs, 0);
    icon(controls.output, 35, 35, ICO_HEADPHONES, SEA);
    label(controls.output, 68, 35, 116, "音频输出", &desk_font_ui, INK);
    controls.device = label(controls.output, 178, 35, 430, "", &desk_font_music, INK);
    lv_obj_set_style_text_align(controls.device, LV_TEXT_ALIGN_RIGHT, 0);
    icon(controls.output, 639, 35, ICO_CHEVRON_RIGHT, MUTED);

    const desk_action_t actions[LEVELS] = {
        DESK_SET_MUSIC_VOLUME, DESK_SET_BROWSER_VOLUME, DESK_SET_GAME_VOLUME, DESK_SET_MONITOR
    };
    for (int index = 0; index < LEVELS; ++index)
        level_create(&controls.levels[index], controls.main, 33, 125 + index * 62, 640, actions[index]);
    box(controls.main, 36, 351, 648, 1, LINE, 0);
    label(controls.main, 42, 401, 130, "桌面场景", &desk_font_ui, INK);
    for (int index = 0; index < 2; ++index) {
        lv_obj_t *scene = button(controls.main, 199 + 247 * index, 371, 230, 60, NULL, FOAM, SEA, run_scene, index);
        controls.scenes[index] = scene;
        controls.captions[index] = label(scene, 0, 30, 230, "", &desk_font_ui, SEA);
        lv_obj_set_style_text_align(controls.captions[index], LV_TEXT_ALIGN_CENTER, 0);
    }

    controls.back = button(body, 480, 18, 146, 52, "返回调节", FOAM, SEA, close_picker, 0);
    controls.picker = box(body, 0, 78, 720, 440, CLEAR, 0);
    for (int index = 0; index < OUTPUTS; ++index) {
        lv_obj_t *row = box(controls.picker, 24, 55 * index, 672, 48, SOFT, 15);
        tap(row, choose_output, index);
        controls.rows[index] = row;
        controls.names[index] = label(row, 21, 24, 538, "", &desk_font_music, INK);
        controls.current[index] = label(row, 581, 24, 82, "当前", &desk_font_ui, SEA);
    }
}

static const char *feedback(void)
{
    if (!desk.connected) return "请连接电脑助手";
    if (!desk.desktop.valid) return "等待电脑同步";
    if (desk.control_pending) return "正在执行";
    if (!strcmp(desk.control_result, "OK")) return "已执行";
    if (!strcmp(desk.control_result, "BUSY")) return "电脑繁忙，请稍后再试";
    if (!strcmp(desk.control_result, "TIMEOUT")) return "电脑未响应";
    if (!strcmp(desk.control_result, "UNCONFIRMED")) return "等待确认，请检查电脑";
    if (!strcmp(desk.control_result, "UNSUPPORTED")) return "当前设备或应用不支持";
    if (desk.control_result[0]) return "执行失败，请检查电脑";
    if (desk.desktop.music > 100 || desk.desktop.browser > 100 || desk.desktop.game > 100)
        return "应用播放声音后可调";
    return "";
}

void desktop_update(void)
{
    if (controls.choosing && !devices_unchanged()) controls.choosing = false;
    lv_obj_set_flag(controls.main, LV_OBJ_FLAG_HIDDEN, controls.choosing);
    lv_obj_set_flag(controls.status, LV_OBJ_FLAG_HIDDEN, controls.choosing);
    lv_obj_set_flag(controls.picker, LV_OBJ_FLAG_HIDDEN, !controls.choosing);
    lv_obj_set_flag(controls.back, LV_OBJ_FLAG_HIDDEN, !controls.choosing);
    if (controls.choosing) {
        for (int index = 0; index < controls.count; ++index) {
            bool current = index == desk.desktop.output;
            background(controls.rows[index], current ? FOAM : SOFT);
            lv_obj_set_flag(controls.current[index], LV_OBJ_FLAG_HIDDEN, !current);
            lv_obj_set_state(controls.rows[index], LV_STATE_DISABLED, desk.control_pending);
        }
        return;
    }

    text(controls.status, feedback());
    bool failed = desk.control_result[0] && strcmp(desk.control_result, "OK");
    foreground(controls.status, failed ? ORANGE : MUTED);
    for (int index = 0; index < LEVELS; ++index) level_update(&controls.levels[index]);
    int output = desk.desktop.output;
    bool devices = connected() && desk.desktop.output_count > 0 && desk.desktop.output_count <= OUTPUTS;
    text(controls.device, !devices ? "不可用" : output < 0 || output >= desk.desktop.output_count ?
         "选择设备" : desk.desktop.outputs[output]);
    lv_obj_set_state(controls.output, LV_STATE_DISABLED, !devices || desk.control_pending);
    for (int index = 0; index < 2; ++index) {
        bool configured = connected() && (desk.desktop.scenes & (1 << index));
        lv_obj_set_state(controls.scenes[index], LV_STATE_DISABLED, !configured || desk.control_pending);
        text(controls.captions[index], configured || !connected() ? (index ? "专注" : "工作") :
             (index ? "专注 · 未配置" : "工作 · 未配置"));
    }
}
