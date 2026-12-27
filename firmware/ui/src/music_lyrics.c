#include "components.h"
#include "src/misc/lv_text_private.h"
#include <string.h>

enum {
    TEXT_FEATHER = 6,
    SYNC_JITTER_MS = 32,
    SYNC_SEEK_MS = 500,
    SYNC_WINDOW_MS = 1000,
    SYNC_MAX_CORRECTION_MS = 120
};

static struct {
    lv_obj_t *frame, *base, *next;
    lv_point_t glyph;
    lv_color_t accent;
    uint32_t start;
    int glyph_width, edge, width, height, line_step;
    unsigned letters, index;
    bool focus, changed, timed;
} lyrics;

static struct {
    uint32_t sequence, sampled, start, base;
    int32_t correction;
    bool playing, resuming;
} clock_state;

uint32_t lyric_position(void)
{
    const uint32_t age = lv_tick_elaps(clock_state.sampled);
    if (!clock_state.playing) return clock_state.base;
    const int32_t drift = clock_state.correction * (int32_t)LV_MIN(age, SYNC_WINDOW_MS) / SYNC_WINDOW_MS;
    return clock_state.base + LV_MIN(age, 1700U) + drift;
}

static void sample_clock(void)
{
    const desk_music_sync_t *sync = &desk.sync;
    const bool playing = desk.playing && desk.connected;
    const bool same_line = clock_state.start == sync->start_ms;
    const bool same_sample = same_line && sync->sequence == clock_state.sequence;
    if (same_sample && clock_state.playing == playing) return;
    const uint32_t prior = lyric_position();
    const int32_t drift = (int32_t)sync->position_ms - (int32_t)prior;
    const bool smooth = same_line && playing && clock_state.playing && !clock_state.resuming &&
                        clock_state.sequence && sync->sequence && LV_ABS(drift) < SYNC_SEEK_MS;
    clock_state.base = same_sample || smooth ? prior : sync->position_ms;
    clock_state.correction = smooth && LV_ABS(drift) > SYNC_JITTER_MS ?
        LV_CLAMP(-SYNC_MAX_CORRECTION_MS, drift, SYNC_MAX_CORRECTION_MS) : 0;
    clock_state.resuming = same_sample && playing;
    clock_state.sampled = lv_tick_get();
    clock_state.sequence = sync->sequence;
    clock_state.start = sync->start_ms;
    clock_state.playing = playing;
}

unsigned lyric_progress(uint32_t position, unsigned letters)
{
    const desk_music_sync_t *sync = &desk.sync;
    const unsigned full = letters * 256;
    if (!letters || sync->end_ms <= sync->start_ms || position >= sync->end_ms) return full;
    if (position <= sync->start_ms) return 0;
    uint32_t elapsed = position - sync->start_ms;
    uint32_t duration = sync->end_ms - sync->start_ms;
    if (sync->count != letters) return (uint64_t)elapsed * full / duration;

    unsigned end = 0;
    while (end < letters && sync->offsets[end] <= elapsed) ++end;
    if (!end) return 0;
    unsigned first = end - 1;
    uint32_t start = sync->offsets[first];
    while (first && sync->offsets[first - 1] == start) --first;
    uint32_t stop = end == letters ? duration : sync->offsets[end];
    return first * 256 + (uint64_t)(elapsed - start) * ((end - first) * 256) / (stop - start);
}

void desk_ui_music_pulse(uint8_t strength)
{
    LV_UNUSED(strength);
}

static void draw_sweep(lv_event_t *event)
{
    if (!lyrics.timed || lyrics.changed) return;
    lv_layer_t *layer = lv_event_get_layer(event);
    const lv_area_t saved = layer->_clip_area;
    lv_area_t area;
    lv_obj_get_content_coords(lyrics.base, &area);
    lv_draw_label_dsc_t paint;
    lv_draw_label_dsc_init(&paint);
    paint.base.layer = layer;
    paint.text = lv_label_get_text(lyrics.base);
    paint.text_static = true;
    lv_obj_init_draw_label_dsc(lyrics.base, LV_PART_MAIN, &paint);
    paint.color = lyrics.accent;
    paint.opa = LV_OPA_COVER;
    const int top = area.y1 + lyrics.glyph.y;
    if (saved.y1 < top) {
        layer->_clip_area.y2 = LV_MIN(saved.y2, top - 1);
        lv_draw_label(layer, &paint, &area);
    }
    int left = area.x1;
    for (int band = 0; band < 4; ++band) {
        int right = area.x1 + lyrics.edge - TEXT_FEATHER + band * (2 * TEXT_FEATHER / 3) - 1;
        layer->_clip_area = (lv_area_t){LV_MAX(saved.x1, left), LV_MAX(saved.y1, top),
                                       LV_MIN(saved.x2, right), LV_MIN(saved.y2, top + lyrics.line_step - 1)};
        if (layer->_clip_area.x1 <= layer->_clip_area.x2 && layer->_clip_area.y1 <= layer->_clip_area.y2) {
            paint.opa = LV_OPA_COVER - 64 * band;
            lv_draw_label(layer, &paint, &area);
        }
        left = right + 1;
    }
    layer->_clip_area = saved;
}

void music_lyrics_create(lv_obj_t *parent)
{
    lyrics.frame = box(parent, 0, 0, 1, 1, CLEAR, 0);
    lyrics.base = label(lyrics.frame, 0, 0, 1, "", &desk_font_display, WHITE);
    lv_label_set_long_mode(lyrics.base, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(lyrics.base, LV_SIZE_CONTENT);
    lv_obj_set_style_text_line_space(lyrics.base, 5, 0);
    lv_obj_add_event_cb(lyrics.base, draw_sweep, LV_EVENT_DRAW_MAIN_END, NULL);
    lyrics.next = label(parent, 74, 369, 876, "", &desk_font_music, WHITE);
    lv_obj_set_style_text_align(lyrics.next, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_opa(lyrics.next, 155, 0);
}

static void float_line(void *object, int32_t offset)
{
    lv_obj_set_style_translate_y(object, offset, 0);
}

void music_lyrics_layout(int left, int middle, int width, bool focus)
{
    if (focus) {
        lv_anim_delete(lyrics.frame, float_line);
        float_line(lyrics.frame, 0);
    }
    const lv_font_t *font = &desk_font_display;
    lyrics.focus = focus;
    lyrics.width = width;
    lyrics.line_step = lv_font_get_line_height(font) + 5;
    lyrics.height = (focus ? 3 : 2) * lyrics.line_step - 5;
    lv_obj_set_pos(lyrics.next, left, focus ? 398 : 371);
    lv_obj_set_width(lyrics.next, width);
    lv_obj_set_style_text_align(lyrics.next, focus ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_pos(lyrics.frame, left, middle - lyrics.height / 2);
    lv_obj_set_size(lyrics.frame, width, lyrics.height);
    lv_obj_set_flag(lyrics.frame, LV_OBJ_FLAG_OVERFLOW_VISIBLE, focus);
    lv_obj_set_style_text_align(lyrics.base, focus ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
    lyrics.changed = true;
}

static void glide(lv_obj_t *object)
{
    lv_anim_delete(object, float_line);
    if (!desk.motion || !lv_obj_is_visible(object) || panel_blocks_scene()) {
        float_line(object, 0);
        return;
    }
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, object);
    lv_anim_set_exec_cb(&animation, float_line);
    lv_anim_set_values(&animation, 8, 0);
    lv_anim_set_duration(&animation, 260);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
    lv_anim_start(&animation);
}

static void place_glyph(unsigned index)
{
    lv_point_t next;
    const unsigned letter = LV_MIN(index, lyrics.letters - 1);
    lv_label_get_letter_pos(lyrics.base, letter, &lyrics.glyph);
    lv_label_get_letter_pos(lyrics.base, letter + 1, &next);
    if (next.y == lyrics.glyph.y) lyrics.glyph_width = next.x - lyrics.glyph.x;
    else {
        const char *line = lv_label_get_text(lyrics.base);
        uint32_t offset = lv_text_encoded_get_byte_id(line, letter);
        uint32_t codepoint = lv_text_encoded_next(line, &offset);
        lyrics.glyph_width = lv_font_get_glyph_width(&desk_font_display, codepoint, 0);
    }
    lyrics.index = index;
}

void music_lyrics_tick(void)
{
    ink_tick();
    if (!lv_obj_is_visible(lyrics.frame) || panel_blocks_scene() || !lyrics.letters) return;
    const unsigned cut = lyric_progress(lyric_position(), lyrics.letters);
    const unsigned index = cut / 256;
    if (lyrics.changed) {
        int width = lyrics.width;
        if (lyrics.focus) {
            lv_point_t size;
            lv_text_get_size(&size, lv_label_get_text(lyrics.base), &desk_font_display, 0, 5,
                             LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            width = LV_MIN(width, size.x + 12);
        }
        lv_obj_set_x(lyrics.base, (lyrics.width - width) / 2);
        lv_obj_set_width(lyrics.base, width);
        lv_obj_update_layout(lyrics.frame);
    }
    int old_row = lyrics.glyph.y;
    if (lyrics.changed || index != lyrics.index) place_glyph(index);
    int edge = index == lyrics.letters ? lv_obj_get_width(lyrics.base) + TEXT_FEATHER :
               lyrics.glyph.x + (int)((cut % 256) * lyrics.glyph_width / 256);
    if (!cut) edge = -TEXT_FEATHER;
    if (lyrics.changed || old_row != lyrics.glyph.y) {
        int height = lv_obj_get_height(lyrics.base);
        if (lyrics.focus) lv_obj_set_flag(lyrics.frame, LV_OBJ_FLAG_OVERFLOW_VISIBLE, height <= lyrics.height);
        int offset = (lyrics.height - height) / 2;
        if (height > lyrics.height)
            offset = LV_CLAMP(lyrics.height - height, -lyrics.glyph.y + (lyrics.focus ? lyrics.line_step : 0), 0);
        lv_obj_set_y(lyrics.base, offset);
        lv_obj_invalidate(lyrics.base);
    } else if (edge != lyrics.edge) {
        lv_area_t dirty;
        lv_obj_get_coords(lyrics.base, &dirty);
        dirty.y1 += lyrics.glyph.y;
        dirty.y2 = LV_MIN(dirty.y2, dirty.y1 + lyrics.line_step - 1);
        dirty.x2 = LV_MIN(dirty.x2, dirty.x1 + LV_MAX(edge, lyrics.edge) + TEXT_FEATHER - 1);
        dirty.x1 += LV_MAX(0, LV_MIN(edge, lyrics.edge) - TEXT_FEATHER);
        if (dirty.x1 <= dirty.x2 && dirty.y1 <= dirty.y2) lv_obj_invalidate_area(lyrics.base, &dirty);
    }
    lyrics.edge = edge;
    lyrics.changed = false;
}

void music_lyrics_update(bool visible, lv_color_t accent)
{
    sample_clock();
    if (ink_update(visible && lyrics.focus, accent)) visible = false;
    const desk_music_sync_t *sync = &desk.sync;
    lv_obj_set_flag(lyrics.frame, LV_OBJ_FLAG_HIDDEN, !visible);
    lv_obj_set_flag(lyrics.next, LV_OBJ_FLAG_HIDDEN, !visible || lyrics.focus);
    if (!visible) {
        lyrics.changed = true;
        return;
    }
    const char *line = !desk.connected || !desk.title[0] ? "等待播放" :
                       lyrics.focus && !desk.lyric[0] ? desk.title :
                       desk.lyric[0] ? desk.lyric : sync->next[0] ? "…" : "暂无歌词";
    bool changed = strcmp(lv_label_get_text(lyrics.base), line) != 0;
    if (changed || lyrics.start != sync->start_ms) {
        text(lyrics.base, line);
        lyrics.letters = lv_text_get_encoded_length(line);
        lyrics.start = sync->start_ms;
        lyrics.changed = true;
        if (changed && !lyrics.focus) glide(lyrics.frame);
    }
    if (!lyrics.focus) text(lyrics.next, desk.connected ? sync->next : "");
    bool timed = sync->end_ms > sync->start_ms && desk.lyric[0];
    if (!lv_color_eq(lyrics.accent, accent) || lyrics.timed != timed) {
        lyrics.accent = accent;
        lyrics.timed = timed;
        lyrics.changed = true;
    }
    lv_opa_t opacity = timed ? 135 : 245;
    if (lv_obj_get_style_text_opa(lyrics.base, 0) != opacity)
        lv_obj_set_style_text_opa(lyrics.base, opacity, 0);
    music_lyrics_tick();
}
