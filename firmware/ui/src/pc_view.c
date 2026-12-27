#include "components.h"
#include <stdio.h>
#include <string.h>

enum { OVERVIEW, LOAD, NETWORK, VIEWS, PAGE_WIDTH = 976, STEP = 992, HEIGHT = 252 };
static struct {
    lv_obj_t *rail, *dots[VIEWS], *stamp[VIEWS], *screen, *action, *audio, *device;
    lv_obj_t *bars[2], *digits[2], *summary_peak[2], *thermal[2], *summary_rate[2];
    lv_obj_t *graphs[2], *values[2], *peaks[2];
    lv_obj_t *load_span[2], *rate_span[2];
    lv_obj_t *speeds[2], *plots[2], *max_rate[2], *battery_text[2], *battery_fill[2];
    int battery_level[2];
    bool night, visible, tracking, dragging;
    unsigned last_sample, last_rate;
    int selected, offset, origin;
    lv_point_t start;
    uint32_t pressed_at;
} pc;

static lv_obj_t *aligned(lv_obj_t *parent, int left, int middle, int width, const char *value,
                         const lv_font_t *font, tone_t tone, lv_text_align_t alignment)
{
    lv_obj_t *item = label(parent, left, middle, width, value, font, tone);
    lv_obj_set_style_text_align(item, alignment, 0);
    return item;
}

static void battery_create(lv_obj_t *strip, int index, int left)
{
    label(strip, left, 25, 105, index ? "键盘" : "鼠标", &desk_font_music, MUTED);
    box(strip, left, 49, 35, 19, MUTED, 5);
    box(strip, left + 2, 51, 31, 15, CARD, 3);
    box(strip, left + 36, 55, 3, 7, MUTED, 2);
    pc.battery_fill[index] = box(strip, left + 4, 53, 27, 11, SEA, 2);
    pc.battery_text[index] = label(strip, left + 48, 58, LV_SIZE_CONTENT, "--", &desk_font_bold, INK);
    pc.battery_level[index] = -1;
}

static void battery_update(int index, int percent)
{
    if (!desk.connected) percent = BATTERY_UNKNOWN;
    if (pc.battery_level[index] == percent && pc.night == desk.night) return;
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

static void audio_update(void)
{
    int output = desk.desktop.output;
    bool available = desk.connected && desk.desktop.valid && desk.desktop.output_count > 0;
    lv_obj_set_state(pc.audio, LV_STATE_DISABLED, !available || desk.control_pending);
    if (!available || output < 0 || output >= desk.desktop.output_count) {
        text(pc.device, available ? "选择设备" : "不可用");
        return;
    }
    const char *name = desk.desktop.outputs[output];
    const char *description = strstr(name, " (");
    if (description && description != name) {
        char brief[sizeof desk.desktop.outputs[0]];
        snprintf(brief, sizeof brief, "%.*s", (int)(description - name), name);
        text(pc.device, brief);
    } else text(pc.device, name);
}

static void manage(lv_event_t *event)
{
    LV_UNUSED(event);
    connection_settings();
}

static void rate_text(char *buffer, size_t size, int64_t bytes)
{
    static const char *const units[] = {"B/s", "KB/s", "MB/s", "GB/s", "TB/s"};
    unsigned unit = 0;
    int64_t scale = 1;
    while (bytes >= scale * 1024 && unit < 4) {
        scale *= 1024;
        ++unit;
    }
    if (unit && bytes < scale * 100) {
        unsigned tenths = (unsigned)((bytes * 10 + scale / 2) / scale);
        snprintf(buffer, size, "%u.%u %s", tenths / 10, tenths % 10, units[unit]);
    } else {
        snprintf(buffer, size, "%u %s", (unsigned)(bytes / scale), units[unit]);
    }
}

static int current(int kind)
{
    if (!desk.connected || !desk.samples) return -1;
    return (kind ? desk.memory : desk.cpu)[DESK_SAMPLES - 1];
}

static void draw_direction(lv_event_t *event)
{
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target(event), &bounds);
    int center = (bounds.x1 + bounds.x2 + 1) / 2, middle = (bounds.y1 + bounds.y2 + 1) / 2;
    int direction = (intptr_t)lv_event_get_user_data(event) ? -1 : 1;
    tone_t tone = lv_area_get_width(&bounds) == 36 ? WHITE : direction == 1 ? SEA : ORANGE;
    lv_layer_t *layer = lv_event_get_layer(event);
    draw_line(layer, center, middle - direction * 9, center, middle + direction * 9, 3, tone, LV_OPA_COVER);
    for (int side = -1; side <= 1; side += 2)
        draw_line(layer, center + side * 8, middle + direction, center, middle + direction * 9,
                  3, tone, LV_OPA_COVER);
}

static void overview(lv_obj_t *page)
{
    for (int kind = 0; kind < 2; ++kind) {
        tone_t tone = kind ? ORANGE : SEA;
        lv_obj_t *card = box(page, 248 * kind, 0, 232, HEIGHT, CARD, 28);
        lv_obj_t *badge = box(card, 24, 24, 44, 44, kind ? PEACH : FOAM, 14);
        icon(badge, 22, 22, kind ? ICO_MEMORY_STICK : ICO_CPU, tone);
        label(card, 81, 46, 146, kind ? "内存占用" : "CPU 使用率", &desk_font_ui, INK);
        pc.digits[kind] = label(card, 24, 119, 190, "--", &desk_font_title, INK);
        box(card, 24, 167, 184, 11, SOFT, 6);
        pc.bars[kind] = box(card, 24, 167, 184, 11, tone, 6);
        lv_obj_add_flag(pc.bars[kind], LV_OBJ_FLAG_HIDDEN);
        pc.summary_peak[kind] = label(card, 24, 211, 190, "", &desk_font_small, MUTED);
    }
    lv_obj_t *list = box(page, 496, 0, 480, HEIGHT, CARD, 28);
    static const char *const titles[] = {"显卡温度", "风扇转速", "下载", "上传"};
    static const uint32_t colors[] = {0xf23f62, 0x5856d6, 0x087df3, 0xf4693d};
    for (int row = 0; row < 4; ++row) {
        int middle = 33 + row * 62;
        lv_obj_t *badge = box(list, 23, middle - 18, 36, 36, CARD, 10);
        lv_obj_set_style_bg_color(badge, lv_color_hex(colors[row]), 0);
        if (row < 2) icon(badge, 18, 18, row ? ICO_WAVES : ICO_MONITOR, WHITE);
        else lv_obj_add_event_cb(badge, draw_direction, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)(row - 2));
        label(list, 77, middle, 147, titles[row], &desk_font_ui, INK);
        lv_obj_t *value = aligned(list, 228, middle, 224, "--", &desk_font_ui, INK, LV_TEXT_ALIGN_RIGHT);
        if (row < 2) pc.thermal[row] = value;
        else pc.summary_rate[row - 2] = value;
        if (row < 3) box(list, 77, middle + 31, 375, 1, LINE, 0);
    }
}

static int64_t peak(int kind, bool network)
{
    const uint8_t *load = kind ? desk.memory : desk.cpu;
    int64_t highest = -1;
    if (!desk.connected || (network && !desk.desktop.valid)) return highest;
    unsigned count = network ? desk.rate_samples : desk.samples;
    for (int index = DESK_SAMPLES - LV_MIN(count, DESK_SAMPLES); index < DESK_SAMPLES; ++index) {
        int64_t value = network ? desk.rates[kind][index] : load[index];
        if (value > highest) highest = value;
    }
    return highest;
}

static void chart(lv_event_t *event)
{
    int series = (int)(intptr_t)lv_event_get_user_data(event);
    int kind = series % 2;
    bool network = series >= 2;
    lv_area_t area;
    lv_obj_get_coords(network ? pc.plots[kind] : pc.graphs[kind], &area);
    lv_layer_t *layer = lv_event_get_layer(event);
    int width = lv_area_get_width(&area) - 20, height = lv_area_get_height(&area) - 14;
    const uint8_t *load = kind ? desk.memory : desk.cpu;
    tone_t tone = kind ? ORANGE : SEA;
    int64_t ceiling = network ? LV_MAX(peak(kind, true), 1) : 100;
    unsigned count = network ? desk.rate_samples : desk.samples;
    int bottom = area.y2 - 7;
    for (int row = 0; row <= (network ? 1 : 3); ++row) {
        int top = bottom - height * row / (network ? 1 : 3);
        draw_line(layer, area.x1 + 1, top, area.x2 - 1, top, 1, LINE, LV_OPA_COVER);
    }
    if (!desk.connected || (network && !desk.desktop.valid)) return;
    lv_draw_rect_dsc_t fill;
    lv_draw_rect_dsc_init(&fill);
    fill.bg_color = color(tone);
    fill.bg_opa = LV_OPA_10;
    fill.radius = network ? 5 : 0;
    int last_left = 0, last_top = 0;
    bool previous = false;
    for (int index = DESK_SAMPLES - LV_MIN(count, DESK_SAMPLES); index < DESK_SAMPLES; ++index) {
        int64_t reading = network ? desk.rates[kind][index] : load[index];
        if (reading < 0) {
            previous = false;
            continue;
        }
        int left = area.x1 + 10 + index * width / (DESK_SAMPLES - 1);
        int top = bottom - (int)(height * reading / ceiling);
        if (network) {
            if (!reading) continue;
            lv_area_t bar = {left - 5, LV_MIN(bottom - 2, top), left + 5, bottom};
            fill.bg_opa = (lv_opa_t)(100 + index * 155 / (DESK_SAMPLES - 1));
            lv_draw_rect(layer, &fill, &bar);
        } else {
            if (previous) {
                for (int step = last_left; step < left; step += 2) {
                    int start = last_top + (top - last_top) * (step - last_left) / (left - last_left);
                    lv_area_t column = {step, start, LV_MIN(step + 1, left - 1), bottom};
                    lv_draw_rect(layer, &fill, &column);
                }
                draw_line(layer, last_left, last_top, left, top, 4, tone, LV_OPA_COVER);
            }
            if (index == DESK_SAMPLES - 1) draw_line(layer, left, top, left + 1, top, 10, tone, LV_OPA_COVER);
        }
        previous = true;
        last_left = left;
        last_top = top;
    }
}

static void trends(lv_obj_t *page)
{
    lv_obj_t *net = box(page, STEP * NETWORK, 0, PAGE_WIDTH, HEIGHT, CARD, 28);
    box(net, 32, HEIGHT / 2, 912, 1, LINE, 0);
    for (int kind = 0; kind < 2; ++kind) {
        tone_t tone = kind ? ORANGE : SEA;
        lv_obj_t *card = box(page, STEP + 496 * kind, 0, 480, HEIGHT, CARD, 28);
        icon(card, 42, 36, kind ? ICO_MEMORY_STICK : ICO_CPU, tone);
        label(card, 68, 36, 190, kind ? "内存占用" : "CPU 使用率", &desk_font_ui, INK);
        pc.peaks[kind] = aligned(card, 260, 37, 192, "", &desk_font_small, MUTED, LV_TEXT_ALIGN_RIGHT);
        pc.values[kind] = label(card, 28, 83, 220, "", &desk_font_title, INK);
        pc.graphs[kind] = box(card, 24, 110, 432, 95, CLEAR, 0);
        lv_obj_add_event_cb(pc.graphs[kind], chart, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)kind);
        pc.load_span[kind] = label(card, 28, 225, 206, "", &desk_font_small, MUTED);
        aligned(card, 348, 225, 104, "现在", &desk_font_small, MUTED, LV_TEXT_ALIGN_RIGHT);

        int offset = kind * (HEIGHT / 2);
        lv_obj_t *symbol = box(net, 32, offset + 17, 44, 44, kind ? PEACH : FOAM, 15);
        lv_obj_add_event_cb(symbol, draw_direction, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)kind);
        label(net, 91, offset + 39, 132, kind ? "上传" : "下载", &desk_font_ui, INK);
        pc.speeds[kind] = label(net, 32, offset + 86, 296, "", &desk_font_title, INK);
        pc.plots[kind] = box(net, 345, offset + 16, 595, 70, CLEAR, 0);
        lv_obj_add_event_cb(pc.plots[kind], chart, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)(kind + 2));
        pc.rate_span[kind] = label(net, 345, offset + 105, 210, "", &desk_font_small, MUTED);
        pc.max_rate[kind] = aligned(net, 610, offset + 105, 330, "", &desk_font_small, MUTED, LV_TEXT_ALIGN_RIGHT);
    }
}

int pc_view_index(void)
{
    return pc.selected;
}

static void move_rail(void *object, int32_t offset)
{
    pc.offset = offset;
    lv_obj_set_x(object, offset);
}

static void paint_dots(void)
{
    for (int index = 0; index < VIEWS; ++index)
        background(pc.dots[index], index == pc.selected ? INK : SWITCH_OFF);
}

static void select_view(int target, bool animate)
{
    pc.selected = LV_CLAMP(0, target, VIEWS - 1);
    paint_dots();
    lv_anim_delete(pc.rail, move_rail);
    int destination = -pc.selected * STEP;
    if (!animate || !desk.motion || pc.offset == destination) {
        move_rail(pc.rail, destination);
        return;
    }
    lv_anim_t slide;
    lv_anim_init(&slide);
    lv_anim_set_var(&slide, pc.rail);
    lv_anim_set_exec_cb(&slide, move_rail);
    lv_anim_set_values(&slide, pc.offset, destination);
    lv_anim_set_duration(&slide, LV_ABS(destination - pc.offset) < 100 ? 140 : 230);
    lv_anim_set_path_cb(&slide, lv_anim_path_ease_out);
    lv_anim_start(&slide);
}

static void drag(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (!pc.visible || desk_ui_modal()) return;
    lv_point_t point;
    lv_indev_get_point(lv_event_get_indev(event), &point);
    if (code == LV_EVENT_PRESSED) {
        pc.start = point;
        pc.tracking = true;
        pc.dragging = false;
        pc.pressed_at = lv_tick_get();
        return;
    }
    if (!pc.tracking) return;
    int across = point.x - pc.start.x, vertical = LV_ABS(point.y - pc.start.y);
    int distance = LV_ABS(across);
    if (!pc.dragging && code != LV_EVENT_PRESS_LOST) {
        if (vertical > 14 && vertical > distance) pc.tracking = false;
        else if (distance > 12 && distance * 2 > vertical * 3) {
            pc.dragging = true;
            pc.origin = pc.offset;
            lv_anim_delete(pc.rail, move_rail);
        }
    }
    if (code == LV_EVENT_PRESSING && pc.dragging && desk.motion) {
        int offset = pc.origin + across;
        int minimum = -(VIEWS - 1) * STEP;
        if (offset > 0) offset = LV_MIN(offset / 4, 54);
        if (offset < minimum) offset = minimum - LV_MIN((minimum - offset) / 4, 54);
        move_rail(pc.rail, offset);
    }
    if (code != LV_EVENT_RELEASED && code != LV_EVENT_PRESS_LOST) return;
    pc.tracking = false;
    if (!pc.dragging) return;
    pc.dragging = false;
    int threshold = lv_tick_elaps(pc.pressed_at) < 260 ? 54 : 118;
    bool advance = code == LV_EVENT_RELEASED && distance >= threshold && distance > vertical;
    select_view(pc.selected + (advance ? (across < 0 ? 1 : -1) : 0), true);
}

void pc_create(lv_obj_t *page)
{
    lv_obj_t *viewport = box(page, 0, 0, PAGE_WIDTH, 346, CLEAR, 0);
    lv_obj_add_flag(viewport, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    const lv_event_code_t events[] = {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST};
    for (unsigned index = 0; index < 4; ++index) lv_obj_add_event_cb(viewport, drag, events[index], NULL);
    int length = STEP * (VIEWS - 1) + PAGE_WIDTH;
    pc.rail = box(viewport, 0, 0, length, 302, CLEAR, 0);
    static const char *const titles[] = {"电脑概览", "性能趋势", "网络速率"};
    for (int index = 0; index < VIEWS; ++index) {
        label(pc.rail, STEP * index + 9, 22, 245, titles[index], &desk_font_ui, INK);
        pc.stamp[index] = aligned(pc.rail, STEP * index + 694, 22, 272, "", &desk_font_small, MUTED, LV_TEXT_ALIGN_RIGHT);
        pc.dots[index] = box(viewport, PAGE_WIDTH / 2 - 5 + (index - 1) * 22, 318, 10, 10, SWITCH_OFF, 5);
    }
    lv_obj_t *content = box(pc.rail, 0, 50, length, HEIGHT, CLEAR, 0);
    overview(content);
    trends(content);
    lv_obj_t *strip = box(page, 0, 346, PAGE_WIDTH, 92, CARD, 27);
    battery_create(strip, 0, 30);
    battery_create(strip, 1, 186);
    box(strip, 326, 20, 1, 52, LINE, 0);
    pc.audio = button(strip, 342, 6, 230, 80, NULL, CLEAR, INK, desktop_outputs, 0);
    icon(pc.audio, 27, 40, ICO_HEADPHONES, SEA);
    label(pc.audio, 55, 19, 145, "音频输出", &desk_font_music, MUTED);
    pc.device = label(pc.audio, 55, 52, 145, "", &desk_font_music, INK);
    icon(pc.audio, 213, 40, ICO_CHEVRON_RIGHT, MUTED);
    pc.screen = button(strip, 590, 17, 172, 58, "扩展屏幕", FOAM, SEA, panel_click, PANEL_SCREEN);
    pc.action = button(strip, 590, 17, 172, 58, "管理连接", FOAM, SEA, manage, 0);
    button(strip, 779, 17, 170, 58, "电脑控制", NAV, NAV_TEXT, panel_click, PANEL_DESKTOP);
    select_view(0, false);
}

void pc_visible(bool visible)
{
    pc.visible = visible;
    pc.tracking = pc.dragging = false;
    select_view(pc.selected, false);
    if (visible) pc_update();
}

static void sampling_span(lv_obj_t **captions, unsigned count)
{
    char span[48];
    if (count) snprintf(span, sizeof span, "最近 %u 次采样", (unsigned)LV_MIN(count, DESK_SAMPLES));
    else snprintf(span, sizeof span, "%s", desk.connected ? "等待采样" : "等待电脑连接");
    for (int kind = 0; kind < 2; ++kind) text(captions[kind], span);
}

void pc_update(void)
{
    if (!pc.visible) return;
    if (pc.night != desk.night) paint_dots();
    audio_update();
    lv_obj_set_flag(pc.screen, LV_OBJ_FLAG_HIDDEN, !desk.screen_sources);
    lv_obj_set_flag(pc.action, LV_OBJ_FLAG_HIDDEN, desk.screen_sources != 0);
    char value[80];
    if (desk.connected && desk.samples) snprintf(value, sizeof value, "更新于  %s", desk.sampled);
    else snprintf(value, sizeof value, "%s", desk.connected ? "等待采样" : "等待电脑连接");
    for (int index = 0; index < VIEWS; ++index) text(pc.stamp[index], value);
    bool valid = desk.connected && desk.desktop.valid;
    unsigned samples = desk.connected ? desk.samples : 0;
    unsigned rates = valid ? desk.rate_samples : 0;
    sampling_span(pc.load_span, samples);
    sampling_span(pc.rate_span, rates);
    for (int kind = 0; kind < 2; ++kind) {
        int usage = current(kind);
        if (usage < 0) snprintf(value, sizeof value, "--");
        else snprintf(value, sizeof value, "%d%%", usage);
        text(pc.digits[kind], value);
        text(pc.values[kind], value);
        lv_obj_set_flag(pc.bars[kind], LV_OBJ_FLAG_HIDDEN, usage <= 0);
        if (usage > 0) lv_obj_set_width(pc.bars[kind], (184 * usage + 99) / 100);
        int thermal = kind ? desk.desktop.fan : desk.desktop.gpu;
        if (valid && thermal >= 0) snprintf(value, sizeof value, "%d %s", thermal, kind ? "RPM" : "°C");
        else snprintf(value, sizeof value, "--");
        text(pc.thermal[kind], value);
        int highest = (int)peak(kind, false);
        if (highest < 0) snprintf(value, sizeof value, "峰值  --");
        else snprintf(value, sizeof value, "峰值  %d%%", highest);
        text(pc.peaks[kind], value);
        text(pc.summary_peak[kind], value);
        int64_t rate = kind ? desk.desktop.up : desk.desktop.down;
        char speed[32] = "--";
        if (valid && rate >= 0) rate_text(speed, sizeof speed, rate);
        text(pc.speeds[kind], speed);
        text(pc.summary_rate[kind], speed);
        int64_t maximum = peak(kind, true);
        if (maximum >= 0) rate_text(speed, sizeof speed, maximum);
        else snprintf(speed, sizeof speed, "--");
        snprintf(value, sizeof value, "峰值  %s", speed);
        text(pc.max_rate[kind], value);
        if (pc.last_sample != samples) lv_obj_invalidate(pc.graphs[kind]);
        if (pc.last_rate != rates) lv_obj_invalidate(pc.plots[kind]);
        battery_update(kind, kind ? desk.keyboard_battery : desk.mouse_battery);
    }
    pc.night = desk.night;
    pc.last_sample = samples;
    pc.last_rate = rates;
}
