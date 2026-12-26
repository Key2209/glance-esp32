#include "components.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    lv_obj_t *cover, *title, *artist, *controls[3], *symbol, *seek, *elapsed, *duration;
    lv_obj_t *art;
    bool dragging;
} player_t;

static player_t mini, full;
static struct {
    player_t player;
    lv_obj_t *mask;
    const uint8_t *art_data, *mask_data;
    char title[sizeof(desk.title)], artist[sizeof(desk.artist)];
} quick;
static lv_obj_t *status;
static lv_obj_t *track_mask, *mini_mask, *lyric_mask;
static lv_image_dsc_t cover_image = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,
               .w = COVER_SIDE, .h = COVER_SIDE, .stride = COVER_SIDE * 2},
    .data_size = COVER_BYTES
};
static lv_image_dsc_t track_image = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8,
               .w = TRACK_W, .h = TRACK_H, .stride = TRACK_W},
    .data_size = TRACK_PIXELS
};
static lv_image_dsc_t lyric_image = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8,
               .w = LYRICS_W, .h = LYRICS_H, .stride = LYRICS_W},
    .data_size = LYRICS_W * LYRICS_H
};
static const lv_image_dsc_t *const albums[] = {&desk_album_day, &desk_album_moon, &desk_album_dawn};

static bool playable(void)
{
    return desk.connected && (desk.title[0] || desk.music_mask);
}

static const char *control_status(void)
{
    if (!desk.connected) return "";
    if (desk.control_pending) return "";
    if (!desk.control_result[0] || !strcmp(desk.control_result, "OK")) return "";
    if (!strcmp(desk.control_result, "BUSY")) return "电脑繁忙";
    if (!strcmp(desk.control_result, "TIMEOUT")) return "电脑未响应";
    return "操作失败";
}

static struct {
    lv_obj_t *surface, *artwork, *shade, *empty, *modes[3], *feedback, *wallpaper, *toolbar, *footer;
    lv_timer_t *timer;
    lv_grad_dsc_t fade;
    bool focus, wide, active, quiet, predicted, playing;
    uint32_t base, accent, sampled, sequence, touched, seek_tick, command_tick;
    int size, target;
    uint16_t duration;
    char track[96], artist[72];
    bool layout_dirty;
} scene = {.target = -1};

static void show_time(lv_obj_t *item, unsigned seconds, bool remaining)
{
    char value[20];
    snprintf(value, sizeof(value), "%s%u:%02u", remaining ? "-" : "", seconds / 60, seconds % 60);
    text(item, value);
}

static uint32_t position_ms(void)
{
    if (scene.target >= 0) return scene.target * 1000U;
    uint32_t elapsed = desk.playing ? LV_MIN(lv_tick_elaps(scene.sampled), 1700U) : 0;
    uint32_t position = desk.sync.sequence ? desk.sync.position_ms : desk.position_s * 1000U;
    return LV_MIN(position + elapsed, desk.duration_s * 1000U);
}

static void sync_transport(void)
{
    bool changed = scene.duration != desk.duration_s || strcmp(scene.track, desk.title) || strcmp(scene.artist, desk.artist);
    if (changed || !desk.connected) {
        strcpy(scene.track, desk.title);
        strcpy(scene.artist, desk.artist);
        scene.duration = desk.duration_s;
        scene.target = -1;
        scene.predicted = false;
    }
    if (scene.sequence != desk.sync.sequence || changed) {
        scene.sequence = desk.sync.sequence;
        scene.sampled = lv_tick_get();
    }
    bool rejected = !desk.control_pending && desk.control_result[0] && strcmp(desk.control_result, "OK");
    if (scene.target >= 0 && (rejected || lv_tick_elaps(scene.seek_tick) > 4800 ||
        (!desk.control_pending && LV_ABS((int)desk.position_s - scene.target) <= 2))) scene.target = -1;
    if (scene.predicted && (desk.playing == scene.playing || rejected || lv_tick_elaps(scene.command_tick) > 2000))
        scene.predicted = false;
}

static void preview_time(player_t *player, unsigned seconds)
{
    show_time(player->elapsed, seconds, false);
    show_time(player->duration, player == &full ? desk.duration_s - LV_MIN(seconds, desk.duration_s) : desk.duration_s,
              player == &full);
}

static void seek_event(lv_event_t *event)
{
    player_t *player = lv_event_get_user_data(event);
    lv_event_code_t code = lv_event_get_code(event);
    scene.touched = lv_tick_get();
    if (code == LV_EVENT_PRESSED) player->dragging = true;
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) player->dragging = false;
    if (!playable() || !desk.duration_s || !desk_media_allows(&desk, MEDIA_SEEK)) return;
    int seconds = (lv_slider_get_value(player->seek) + 5) / 10;
    preview_time(player, seconds);
    if (code == LV_EVENT_RELEASED && seconds != (int)(position_ms() / 1000U)) {
        scene.target = seconds;
        scene.seek_tick = lv_tick_get();
        send_action(DESK_SEEK, seconds);
    }
}

static void timeline(player_t *player, lv_obj_t *parent, int left, int middle, int width)
{
    lv_obj_t *seek = player->seek = lv_slider_create(parent);
    lv_obj_remove_style_all(seek);
    lv_obj_add_flag(seek, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_set_pos(seek, left, middle - 3);
    lv_obj_set_size(seek, width, 6);
    lv_obj_set_ext_click_area(seek, 24);
    for (int index = 0; index < 3; ++index) {
        lv_part_t part = index == 0 ? LV_PART_MAIN : index == 1 ? LV_PART_INDICATOR : LV_PART_KNOB;
        lv_obj_set_style_radius(seek, LV_RADIUS_CIRCLE, part);
        lv_obj_set_style_bg_opa(seek, LV_OPA_COVER, part);
    }
    lv_obj_set_style_pad_all(seek, player == &mini ? 5 : 0, LV_PART_KNOB);
    lv_obj_set_style_pad_all(seek, 8, LV_PART_KNOB | LV_STATE_PRESSED);
    lv_obj_add_event_cb(seek, seek_event, LV_EVENT_PRESSED, player);
    lv_obj_add_event_cb(seek, seek_event, LV_EVENT_VALUE_CHANGED, player);
    lv_obj_add_event_cb(seek, seek_event, LV_EVENT_RELEASED, player);
    lv_obj_add_event_cb(seek, seek_event, LV_EVENT_PRESS_LOST, player);
    player->elapsed = label(parent, left, middle + 26, 95, "", &lv_font_montserrat_16, MUTED);
    player->duration = label(parent, left + width - 95, middle + 26, 95, "", &lv_font_montserrat_16, MUTED);
    lv_obj_set_style_text_align(player->duration, LV_TEXT_ALIGN_RIGHT, 0);
}

static void timeline_tick(player_t *player)
{
    if (!playable() || !desk.duration_s || player->dragging || lv_slider_is_dragged(player->seek)) return;
    int value = (int)position_ms() / 100;
    if (lv_slider_get_value(player->seek) != value) lv_slider_set_value(player->seek, value, LV_ANIM_OFF);
    preview_time(player, value / 10);
}

static void timeline_update(player_t *player)
{
    bool visible = playable() && desk.duration_s;
    lv_obj_set_flag(player->elapsed, LV_OBJ_FLAG_HIDDEN, !visible);
    lv_obj_set_flag(player->duration, LV_OBJ_FLAG_HIDDEN, !visible);
    lv_obj_set_flag(player->seek, LV_OBJ_FLAG_HIDDEN, !visible);
    if (!visible) {
        player->dragging = false;
        return;
    }
    if (player->dragging || lv_slider_is_dragged(player->seek)) return;
    bool disabled = !desk_media_allows(&desk, MEDIA_SEEK);
    lv_obj_set_state(player->seek, LV_STATE_DISABLED, disabled);
    lv_opa_t opacity = disabled ? LV_OPA_TRANSP : LV_OPA_COVER;
    if (lv_obj_get_style_bg_opa(player->seek, LV_PART_KNOB) != opacity)
        lv_obj_set_style_bg_opa(player->seek, opacity, LV_PART_KNOB);
    if (player == &mini && !lv_color_eq(lv_obj_get_style_bg_color(player->seek, LV_PART_MAIN), color(LINE))) {
        lv_obj_set_style_bg_color(player->seek, color(LINE), LV_PART_MAIN);
        lv_obj_set_style_bg_color(player->seek, color(SEA), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(player->seek, color(SEA), LV_PART_KNOB);
    }
    int maximum = desk.duration_s * 10;
    if (lv_slider_get_max_value(player->seek) != maximum) lv_slider_set_range(player->seek, 0, maximum);
    timeline_tick(player);
}

static void transport_click(lv_event_t *event)
{
    if (desk.control_pending) return;
    desk_action_t action = (desk_action_t)(intptr_t)lv_event_get_user_data(event);
    scene.touched = lv_tick_get();
    if (action == DESK_PLAY_PAUSE) {
        scene.predicted = true;
        scene.playing = !desk.playing;
        scene.command_tick = lv_tick_get();
    }
    send_action(action, 0);
}

static void controls(player_t *player, lv_obj_t *parent, int center, int middle, int step, int size)
{
    const bool compact = player != &full;
    const lv_image_dsc_t *symbols[] = {&desk_previous, &desk_play, &desk_next};
    const desk_action_t actions[] = {DESK_PREVIOUS, DESK_PLAY_PAUSE, DESK_NEXT};
    for (int index = 0; index < 3; ++index) {
        int diameter = index == 1 ? size : compact ? 56 : 72;
        lv_obj_t *btn = button(parent, center + (index - 1) * step - diameter / 2, middle - diameter / 2,
                               diameter, diameter, NULL, CLEAR, INK, transport_click, actions[index]);
        lv_obj_t *symbol = image(btn, (diameter - 48) / 2, (diameter - 48) / 2, symbols[index]);
        lv_obj_set_style_image_recolor(symbol, color(compact ? INK : WHITE), 0);
        if (compact) lv_image_set_scale(symbol, index == 1 ? 204 : 182);
        lv_obj_set_style_bg_color(btn, lv_color_white(), 0);
        lv_obj_set_style_bg_opa(btn, 38, LV_STATE_PRESSED);
        lv_obj_set_style_opa(btn, 210, LV_STATE_PRESSED);
        player->controls[index] = btn;
        if (index == 1) player->symbol = symbol;
    }
}

void mini_player(lv_obj_t *page)
{
    lv_obj_t *bar = box(page, 0, 338, 976, 100, CARD, 26);
    lv_obj_t *info = button(bar, 0, 0, 696, 100, NULL, CLEAR, INK, page_click, DESK_MUSIC);
    lv_obj_t *cover = box(info, 15, 14, 72, 72, SOFT, 16);
    lv_obj_set_style_clip_corner(cover, true, 0);
    icon(cover, 36, 36, ICO_MUSIC_2, MUTED);
    mini.cover = image(cover, -124, -124, albums[0]);
    lv_image_set_scale(mini.cover, 58);
    mini.title = label(info, 108, 34, 272, "", &desk_font_music, INK);
    mini.artist = label(info, 109, 68, 270, "", &desk_font_music, MUTED);
    lv_label_set_long_mode(mini.title, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_long_mode(mini.artist, LV_LABEL_LONG_SCROLL_CIRCULAR);
    mini_mask = lv_image_create(info);
    lv_image_set_pivot(mini_mask, 0, 0);
    lv_image_set_scale(mini_mask, 150);
    lv_obj_set_pos(mini_mask, 108, 19);
    timeline(&mini, bar, 399, 37, 274);
    controls(&mini, bar, 838, 50, 85, 66);
}

enum { MODE_ART, MODE_LYRICS, MODE_BACK };

static void hide_chrome(bool quiet)
{
    scene.quiet = quiet;
    lv_obj_set_flag(scene.toolbar, LV_OBJ_FLAG_HIDDEN, quiet);
    lv_obj_set_flag(scene.footer, LV_OBJ_FLAG_HIDDEN, quiet);
    scene.touched = lv_tick_get();
}

static void stage_click(lv_event_t *event)
{
    LV_UNUSED(event);
    if (scene.focus) hide_chrome(!scene.quiet);
    else if (playable() && !desk.music_mask) desk_ui_music_mode(true, scene.wide);
}

static void mode_click(lv_event_t *event)
{
    int mode = (int)(intptr_t)lv_event_get_user_data(event);
    if (mode == MODE_BACK) desk_ui_back();
    else if (mode == MODE_LYRICS) desk_ui_music_mode(!scene.focus, scene.wide);
    else desk_ui_music_mode(false, scene.focus ? scene.wide : !scene.wide);
}

static void draw_mode(lv_event_t *event)
{
    lv_obj_t *button_obj = lv_event_get_target(event);
    lv_area_t area;
    lv_obj_get_coords(button_obj, &area);
    int cx = area.x1 + 28, cy = area.y1 + 28;
    lv_layer_t *layer = lv_event_get_layer(event);
    if (button_obj == scene.modes[MODE_LYRICS]) {
        for (int index = 0; index < 3; ++index) {
            int top = cy - 8 + index * 8;
            draw_line(layer, cx - 11, top, cx + (index == 2 ? 4 : 11), top, 3, WHITE, 255);
        }
    } else {
        draw_line(layer, cx - 11, cy - 4, cx, cy + 6, 3, WHITE, 255);
        draw_line(layer, cx, cy + 6, cx + 11, cy - 4, 3, WHITE, 255);
    }
}

static void backdrop(lv_color_t hue, lv_color_t glow)
{
    enum { WIDTH = DESK_WIDTH, HEIGHT = DESK_HEIGHT };
    static const uint8_t dither[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    static lv_image_dsc_t texture = {
        .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,
                   .w = WIDTH, .h = HEIGHT, .stride = WIDTH * 2},
        .data_size = WIDTH * HEIGHT * 2
    };
    if (!texture.data) texture.data = lv_malloc(texture.data_size);
    if (!texture.data) return;
    lv_image_cache_drop(&texture);
    uint16_t *pixels = (uint16_t *)texture.data;
    if (scene.focus) {
        ink_backdrop(pixels, hue, glow);
        lv_image_set_src(scene.wallpaper, &texture);
        lv_obj_invalidate(scene.wallpaper);
        return;
    }
    lv_color_t shadow = lv_color_mix(lv_color_hex(0x090a15), hue, 164);
    for (int row = 0; row < HEIGHT; row += 4) {
        for (int column = 0; column < WIDTH; column += 4) {
            int column_dist = column - 200, row_dist = row - 120;
            int near = LV_MAX(0, 220 - (column_dist * column_dist + row_dist * row_dist) / (19 * 64));
            column_dist = column - 1040;
            row_dist = row - 664;
            int far = LV_MAX(0, 130 - (column_dist * column_dist + row_dist * row_dist) / (32 * 64));
            int wash = LV_CLAMP(0, 125 + near / 2 - row / 4, 255);
            lv_color_t base = lv_color_mix(hue, shadow, wash);
            lv_color_t tint = lv_color_mix(glow, base, (near * near) / 530 + (far * far) / 390);
            unsigned red = tint.red * 31, green = tint.green * 63, blue = tint.blue * 31;
            for (int dy = 0; dy < 4; ++dy) {
                uint16_t *line = pixels + (row + dy) * WIDTH + column;
                for (int dx = 0; dx < 4; ++dx) {
                    unsigned threshold = 16 * dither[dy][dx] + 8;
                    line[dx] = (((red + threshold) / 255) << 11) |
                               (((green + threshold) / 255) << 5) | ((blue + threshold) / 255);
                }
            }
        }
    }
    lv_image_set_src(scene.wallpaper, &texture);
    lv_obj_invalidate(scene.wallpaper);
}

static void apply_palette(void)
{
    static const uint8_t *painted;
    static bool was_focus;
    static char painted_title[96];
    const uint8_t *title = scene.focus ? desk.title_ink.pixels : NULL;
    bool repaint = was_focus != scene.focus || painted != title ||
                   (scene.focus && strcmp(painted_title, desk.title));
    uint32_t base = desk.connected && desk.sync.base ? desk.sync.base : 0x253c5e;
    uint32_t accent = desk.connected && desk.sync.accent ? desk.sync.accent : 0xb6ede6;
    if (base == scene.base && accent == scene.accent && !scene.layout_dirty && !repaint) return;
    painted = title;
    was_focus = scene.focus;
    if (scene.focus) strcpy(painted_title, desk.title);
    bool changed = base != scene.base || accent != scene.accent;
    scene.base = base;
    scene.accent = accent;
    lv_color_t hue = lv_color_hex(base);
    lv_color_t glow = lv_color_hex(accent);
    bool wide = scene.wide && !scene.focus;
    lv_obj_set_style_bg_color(scene.surface, hue, 0);
    if (changed || repaint) backdrop(hue, glow);
    lv_obj_set_flag(scene.wallpaper, LV_OBJ_FLAG_HIDDEN, wide);
    lv_obj_set_style_text_color(status, glow, 0);
    scene.fade = (lv_grad_dsc_t){
        .dir = LV_GRAD_DIR_HOR, .stops_count = 2,
        .stops = {{.color = hue, .opa = 0, .frac = 0}, {.color = hue, .opa = 255, .frac = 255}}
    };
    lv_obj_set_style_bg_grad(scene.shade, &scene.fade, 0);
    lv_obj_invalidate(scene.shade);
    scene.layout_dirty = false;
}

static void move_label(lv_obj_t *item, int left, int middle, int width)
{
    lv_obj_set_pos(item, left, middle - lv_font_get_line_height(lv_obj_get_style_text_font(item, 0)) / 2);
    lv_obj_set_width(item, width);
}

static void set_size(lv_obj_t *art, int side, int original)
{
    if (!art) return;
    lv_image_set_pivot(art, 0, 0);
    lv_image_set_scale(art, (side * 256 + original - 1) / original);
}

static void arrange_art(void)
{
    int side = scene.wide ? 600 : 356;
    int left = scene.wide ? -134 : 54;
    scene.size = side;
    lv_obj_set_pos(scene.artwork, left, scene.wide ? 0 : 122);
    lv_obj_set_size(scene.artwork, side, side);
    lv_obj_set_style_radius(scene.artwork, scene.wide ? 0 : 20, 0);
    lv_obj_set_style_clip_corner(scene.artwork, !scene.wide, 0);
    move_label(scene.empty, 0, side / 2, side);
    set_size(full.cover, side, 320);
    if (full.art && cover_image.data) set_size(full.art, side, cover_image.header.w);
    lv_obj_set_flag(scene.shade, LV_OBJ_FLAG_HIDDEN, scene.focus || !scene.wide);
}

static void arrange_controls(int left, int width, int middle, int center, int bottom)
{
    lv_obj_set_pos(full.seek, left, middle - 3);
    lv_obj_set_size(full.seek, width, 6);
    move_label(full.elapsed, left, middle + 25, 98);
    move_label(full.duration, left + width - 98, middle + 25, 98);
    for (int index = 0; index < 3; ++index) {
        int size = index == 1 ? 84 : 72;
        lv_obj_set_pos(full.controls[index], center + (index - 1) * 112 - size / 2, bottom - size / 2);
    }
}

void desk_ui_music_mode(bool lyrics, bool wide)
{
    scene.focus = lyrics && !desk.music_mask;
    if (scene.timer) lv_timer_set_period(scene.timer, scene.focus ? LV_DEF_REFR_PERIOD : 30);
    scene.wide = wide;
    scene.layout_dirty = true;
    lv_obj_set_style_bg_opa(scene.modes[MODE_LYRICS], scene.focus ? 42 : 0, 0);
    lv_obj_set_style_bg_opa(scene.modes[MODE_ART], wide && !scene.focus ? 42 : 0, 0);
    lv_obj_set_flag(status, LV_OBJ_FLAG_HIDDEN, scene.focus);
    if (scene.focus) {
        music_lyrics_layout(62, 297, 900, true);
        arrange_controls(98, 828, 31, 512, 108);
    } else {
        music_lyrics_layout(473, 298, 500, false);
        arrange_controls(473, 500, 31, 723, 108);
        arrange_art();
    }
    lv_obj_set_flag(scene.shade, LV_OBJ_FLAG_HIDDEN, scene.focus || !scene.wide);
    hide_chrome(scene.focus);
    music_update();
}

void music_open(void)
{
    lv_obj_remove_flag(scene.surface, LV_OBJ_FLAG_HIDDEN);
    desk_ui_music_mode(false, scene.wide);
}

void music_close(void)
{
    lv_obj_add_flag(scene.surface, LV_OBJ_FLAG_HIDDEN);
    scene.active = false;
    lv_timer_pause(scene.timer);
}

bool music_back(void)
{
    if (!scene.focus) return false;
    desk_ui_music_mode(false, scene.wide);
    return true;
}

static void visual_tick(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    if (!scene.active) return;
    if (scene.focus && !scene.quiet && !full.dragging && !desk.control_pending && lv_tick_elaps(scene.touched) > 3300)
        hide_chrome(true);
    if (!scene.quiet && !full.dragging) timeline_tick(&full);
    music_lyrics_tick();
}

void music_visible(bool active)
{
    if (!scene.timer || scene.active == active) return;
    scene.active = active;
    if (active) {
        scene.touched = lv_tick_get();
        lv_timer_resume(scene.timer);
        visual_tick(NULL);
    } else lv_timer_pause(scene.timer);
}

void music_create(lv_obj_t *page)
{
    lv_obj_t *root = lv_obj_get_parent(lv_obj_get_parent(page));
    lv_obj_t *surface = scene.surface = box(root, 0, 0, DESK_WIDTH, DESK_HEIGHT, CARD, 0);
    lv_obj_add_flag(surface, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(surface, stage_click, LV_EVENT_CLICKED, NULL);
    scene.wallpaper = lv_image_create(surface);
    lv_obj_remove_flag(scene.wallpaper, LV_OBJ_FLAG_CLICKABLE);
    scene.artwork = box(surface, 0, 0, 356, 356, CLEAR, 20);
    lv_obj_set_style_bg_color(scene.artwork, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scene.artwork, 18, 0);
    lv_obj_add_flag(scene.artwork, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scene.artwork, mode_click, LV_EVENT_CLICKED, (void *)(intptr_t)MODE_ART);
    scene.empty = label(scene.artwork, 0, 178, 356, LV_SYMBOL_AUDIO, &lv_font_montserrat_48, WHITE);
    lv_obj_set_style_text_align(scene.empty, LV_TEXT_ALIGN_CENTER, 0);
    full.cover = image(scene.artwork, 0, 0, albums[0]);
    scene.shade = box(surface, 180, 0, 286, DESK_HEIGHT, WHITE, 0);
    full.title = label(surface, 472, 124, 501, "", &desk_font_display, WHITE);
    full.artist = label(surface, 474, 177, 498, "", &desk_font_music, WHITE);
    lv_obj_set_style_text_opa(full.artist, 185, 0);
    lv_label_set_long_mode(full.title, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_long_mode(full.artist, LV_LABEL_LONG_SCROLL_CIRCULAR);
    ink_create(surface);
    music_lyrics_create(surface);
    scene.footer = box(surface, 0, 430, 1024, 170, CLEAR, 0);
    timeline(&full, scene.footer, 0, 0, 448);
    lv_obj_set_style_bg_color(full.seek, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(full.seek, 62, LV_PART_MAIN);
    lv_obj_set_style_bg_color(full.seek, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_color(full.seek, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(full.seek, 235, LV_PART_INDICATOR);
    foreground(full.elapsed, WHITE);
    foreground(full.duration, WHITE);
    lv_obj_set_style_text_opa(full.elapsed, 190, 0);
    lv_obj_set_style_text_opa(full.duration, 160, 0);
    controls(&full, scene.footer, 0, 0, 112, 84);
    scene.toolbar = box(surface, 0, 0, 1024, 90, CLEAR, 0);
    status = label(scene.toolbar, 474, 48, 168, "", &desk_font_small, WHITE);
    scene.feedback = label(scene.toolbar, 650, 48, 187, "", &desk_font_small, WHITE);
    lv_obj_set_style_text_align(scene.feedback, LV_TEXT_ALIGN_RIGHT, 0);
    const int centers[] = {876, 951, 56};
    for (int index = 0; index < 3; ++index) {
        lv_obj_t *mode = scene.modes[index] = button(scene.toolbar, centers[index] - 28, 20, 56, 56, NULL, CLEAR, WHITE, mode_click, index);
        lv_obj_set_style_bg_color(mode, lv_color_white(), 0);
        lv_obj_set_style_bg_opa(mode, index == MODE_BACK ? 28 : 0, 0);
        if (index == MODE_ART) icon(mode, 28, 27, ICO_LAYERS, WHITE);
        else lv_obj_add_event_cb(mode, draw_mode, LV_EVENT_DRAW_MAIN, NULL);
    }
    track_mask = lv_image_create(surface);
    lyric_mask = lv_image_create(surface);
    lv_obj_set_pos(track_mask, 473, 104);
    lv_obj_set_pos(lyric_mask, 65, 130);
    scene.size = 356;
    scene.timer = lv_timer_create(visual_tick, 65, NULL);
    lv_timer_pause(scene.timer);
    desk_ui_music_mode(false, false);
}

static void set_art(player_t *player, bool visible)
{
    if (visible) {
        if (!player->art) player->art = lv_image_create(lv_obj_get_parent(player->cover));
        lv_image_set_src(player->art, &cover_image);
        set_size(player->art, player == &mini ? 72 : scene.size, cover_image.header.w);
        lv_obj_invalidate(player->art);
    }
    if (player->art) lv_obj_set_flag(player->art, LV_OBJ_FLAG_HIDDEN, !visible);
}

static void update_transport(player_t *player)
{
    const bool enabled = playable();
    const bool playing = enabled && (scene.predicted ? scene.playing : desk.playing);
    const lv_image_dsc_t *symbol = playing ? &desk_pause : &desk_play;
    if (lv_image_get_src(player->symbol) != symbol) lv_image_set_src(player->symbol, symbol);
    for (int index = 0; index < 3; ++index) {
        if (player != &full) {
            lv_obj_t *glyph = lv_obj_get_child(player->controls[index], 0);
            if (!lv_color_eq(lv_obj_get_style_image_recolor(glyph, 0), color(INK)))
                lv_obj_set_style_image_recolor(glyph, color(INK), 0);
        }
        lv_obj_set_state(player->controls[index], LV_STATE_DISABLED,
                         !desk.connected || (!enabled && index != 1) || !desk_media_allows(&desk, 1U << index));
    }
}

static void update_player(player_t *player)
{
    const bool enabled = playable();
    const lv_image_dsc_t *cover = albums[desk.album % DESK_CHOICES];
    if (lv_image_get_src(player->cover) != cover) lv_image_set_src(player->cover, cover);
    lv_obj_set_flag(player->cover, LV_OBJ_FLAG_HIDDEN, !enabled || !desk.simulation || desk.music_mask || desk.music_cover);
    lv_obj_set_flag(player->title, LV_OBJ_FLAG_HIDDEN, (desk.connected && desk.music_mask != NULL) || (player == &full && scene.focus));
    lv_obj_set_flag(player->artist, LV_OBJ_FLAG_HIDDEN, (desk.connected && desk.music_mask != NULL) || (player == &full && scene.focus));
    text(player->title, enabled ? desk.title : desk.connected ? "暂无曲目" : "电脑离线");
    text(player->artist, enabled ? desk.artist : desk.connected ? "在电脑上选择一首歌" : "连接数据线并启动电脑助手");
    update_transport(player);
    timeline_update(player);
}

static void quick_open_music(lv_event_t *event)
{
    LV_UNUSED(event);
    panel_close();
    desk_ui_show(DESK_MUSIC);
}

static void quick_deleted(lv_event_t *event)
{
    LV_UNUSED(event);
    memset(&quick, 0, sizeof(quick));
}

void music_quick_create(lv_obj_t *card)
{
    lv_obj_add_event_cb(card, quick_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_t *info = button(card, 0, 0, 324, 92, NULL, CLEAR, INK, quick_open_music, 0);
    lv_obj_t *art = box(info, 16, 14, 64, 64, SOFT, 14);
    lv_obj_set_style_clip_corner(art, true, 0);
    icon(art, 32, 32, ICO_MUSIC_2, MUTED);
    quick.player.cover = lv_image_create(art);
    quick.player.title = label(info, 94, 30, 184, "", &desk_font_music, INK);
    quick.player.artist = label(info, 94, 62, 184, "", &desk_font_music, MUTED);
    quick.mask = lv_image_create(info);
    lv_obj_set_pos(quick.mask, 94, 24);
    set_size(quick.mask, 184, TRACK_W);
    icon(info, 297, 46, ICO_CHEVRON_RIGHT, MUTED);
    controls(&quick.player, card, 162, 128, 94, 64);
}

void music_quick_update(void)
{
    if (!quick.player.cover) return;
    bool enabled = playable();
    const uint8_t *art = enabled ? cover_image.data : NULL;
    const lv_image_dsc_t *cover = art ? &cover_image : albums[desk.album % DESK_CHOICES];
    bool show_cover = art || (enabled && desk.simulation && !desk.music_mask);
    lv_obj_set_flag(quick.player.cover, LV_OBJ_FLAG_HIDDEN, !show_cover);
    if (show_cover && (quick.art_data != art || lv_image_get_src(quick.player.cover) != cover)) {
        lv_image_set_src(quick.player.cover, cover);
        set_size(quick.player.cover, 64, art ? cover_image.header.w : 320);
        lv_obj_invalidate(quick.player.cover);
    }
    quick.art_data = art;
    const uint8_t *mask = enabled ? desk.music_mask : NULL;
    lv_obj_set_flag(quick.mask, LV_OBJ_FLAG_HIDDEN, !mask);
    lv_obj_set_flag(quick.player.title, LV_OBJ_FLAG_HIDDEN, mask != NULL);
    lv_obj_set_flag(quick.player.artist, LV_OBJ_FLAG_HIDDEN, mask != NULL);
    if (mask) {
        if (quick.mask_data != mask) lv_image_set_src(quick.mask, &track_image);
        if (!lv_color_eq(lv_obj_get_style_image_recolor(quick.mask, 0), color(INK)))
            lv_obj_set_style_image_recolor(quick.mask, color(INK), 0);
    } else {
        const char *title = enabled ? desk.title : desk.connected ? "暂无曲目" : "电脑离线";
        const char *artist = enabled ? desk.artist : desk.connected ? "在电脑上选择一首歌" : "等待连接";
        if (strcmp(quick.title, title)) {
            strcpy(quick.title, title);
            lv_label_set_text(quick.player.title, title);
        }
        if (strcmp(quick.artist, artist)) {
            strcpy(quick.artist, artist);
            lv_label_set_text(quick.player.artist, artist);
        }
    }
    quick.mask_data = mask;
    update_transport(&quick.player);
}

void music_update(void)
{
    const bool masks = desk.connected && desk.music_mask;
    const bool image_lyrics = masks && desk.has_lyrics;
    const uint8_t *art = playable() ? desk.music_cover : NULL;
    if (masks && scene.focus) {
        desk_ui_music_mode(false, scene.wide);
        return;
    }
    if (art != cover_image.data) {
        lv_image_cache_drop(&cover_image);
        cover_image.data = art;
        if (art) {
            unsigned side = desk.cover_side == COVER_JPEG_SIDE ? COVER_JPEG_SIDE : COVER_SIDE;
            cover_image.header.w = cover_image.header.h = side;
            cover_image.header.stride = 2 * side;
            cover_image.data_size = side * side * 2;
        }
        set_art(&mini, art != NULL);
        set_art(&full, art != NULL);
    }
    lv_obj_set_flag(scene.artwork, LV_OBJ_FLAG_HIDDEN, image_lyrics || scene.focus);
    lv_obj_set_flag(scene.empty, LV_OBJ_FLAG_HIDDEN, art || (desk.simulation && playable()));
    lv_obj_set_flag(track_mask, LV_OBJ_FLAG_HIDDEN, !masks);
    lv_obj_set_flag(mini_mask, LV_OBJ_FLAG_HIDDEN, !masks);
    lv_obj_set_flag(lyric_mask, LV_OBJ_FLAG_HIDDEN, !image_lyrics);
    lv_obj_set_state(scene.modes[MODE_LYRICS], LV_STATE_DISABLED, masks);
    if (masks) {
        lv_image_cache_drop(&track_image);
        lv_image_cache_drop(&lyric_image);
        track_image.data = desk.music_mask;
        lyric_image.data = desk.music_mask + TRACK_PIXELS;
        lv_image_set_src(track_mask, &track_image);
        lv_image_set_src(mini_mask, &track_image);
        lv_image_set_src(lyric_mask, &lyric_image);
        lv_obj_set_style_image_recolor(track_mask, color(WHITE), 0);
        lv_obj_set_style_image_recolor(mini_mask, color(INK), 0);
        lv_obj_set_style_image_recolor(lyric_mask, color(WHITE), 0);
    }
    sync_transport();
    if (lv_obj_is_visible(scene.surface)) apply_palette();
    update_player(&mini);
    update_player(&full);
    bool lyrics = playable() && !masks && (desk.lyric[0] || (scene.focus && desk.sync.next[0]));
    music_lyrics_update(lyrics || scene.focus, lv_color_hex(scene.accent));
    text(status, !desk.connected ? "等待连接" : !playable() ? "已连接" : desk.playing ? "正在播放" : "已暂停");
    text(scene.feedback, control_status());

}
