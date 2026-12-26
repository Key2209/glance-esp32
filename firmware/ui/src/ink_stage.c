#include "components.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include <string.h>

enum { INK_FADE_MS = 200, INK_FEATHER = 9 };

static struct {
    lv_obj_t *layer;
    lv_image_dsc_t image;
    lv_color_t colors[5];
    uint32_t started;
    unsigned letters, split;
    int edge[2], left[2], right[2];
    lv_opa_t opacity;
    bool active, fresh, fading;
    char line[sizeof desk.lyric];
} ink;

static uint16_t rgb565(lv_color_t color_value)
{
    return ((color_value.red >> 3) << 11) | ((color_value.green >> 2) << 5) | (color_value.blue >> 3);
}

void ink_backdrop(uint16_t *pixels, lv_color_t hue, lv_color_t accent)
{
    const desk_ink_t *title = &desk.title_ink;
    const lv_color_t night = lv_color_hex(0x020409);
    lv_color_hsv_t tint = lv_color_to_hsv(hue);
    if (tint.s < 18) tint = lv_color_to_hsv(accent);
    const unsigned angle = tint.s < 18 ? 208 : tint.h;
    const lv_color_t pigment = lv_color_hsv_to_rgb(angle, 88, 51);
    const lv_color_t mist = lv_color_mix(pigment, night, 54);
    int width = 0, height = 0;
    if (title->pixels && title->width && title->height) {
        width = LV_MIN(1012, 352 * title->width / title->height);
        height = LV_MAX(1, width * title->height / title->width);
    }
    int left = (DESK_WIDTH - width) / 2, top = (DESK_HEIGHT - height) / 2;
    static uint16_t sample[DESK_WIDTH];
    for (int column = 0; column < width; ++column) sample[column] = column * title->width / width;
    uint32_t grain = 137;
    for (int row = 0; row < DESK_HEIGHT; ++row) {
        int distance = LV_ABS(row - 300);
        const uint8_t *mask = row < top || row >= top + height ? NULL :
            title->pixels + ((row - top) * title->height / height) * title->width;
        lv_color_t wash = lv_color_mix(pigment, night, 156 + LV_MIN(85, distance / 2));
        lv_color_t colors[4] = {night, lv_color_mix(wash, mist, 80), lv_color_mix(wash, mist, 172), wash};
        uint16_t shades[4][4];
        for (int alpha = 1; alpha <= 3; ++alpha)
            for (int level = 0; level < 4; ++level)
                shades[alpha][level] = rgb565(lv_color_mix(night, colors[alpha], level * 8));
        for (int start = 0; start < DESK_WIDTH; start += 8) {
            int offset = start - 512;
            int light = LV_MAX(0, 195 - (offset * offset / 5 + distance * distance) / 427);
            for (int level = 0; level < 4; ++level)
                shades[0][level] = rgb565(lv_color_mix(mist, night, light + 6 * level));
            for (int column = start; column < start + 8; ++column) {
                grain = grain * 1664525u + 1013904223u;
                int alpha = mask && column >= left && column < left + width ? mask[sample[column - left]] >> 6 : 0;
                *pixels++ = shades[alpha][grain >> 30];
            }
        }
    }
}

static void stamp(lv_layer_t *layer, lv_draw_image_dsc_t *paint, const lv_area_t *source,
                  int left, int top, int right, int bottom, lv_color_t color_value)
{
    const lv_area_t saved = layer->_clip_area;
    const lv_area_t clip = {LV_MAX(left, saved.x1), LV_MAX(top, saved.y1),
                            LV_MIN(right, saved.x2), LV_MIN(bottom, saved.y2)};
    if (clip.x1 > clip.x2 || clip.y1 > clip.y2) return;
    layer->_clip_area = clip;
    paint->recolor = color_value;
    lv_draw_image(layer, paint, source);
    layer->_clip_area = saved;
}

static lv_area_t row_area(unsigned row)
{
    lv_area_t area;
    lv_obj_get_coords(ink.layer, &area);
    if (ink.split) {
        if (row) area.y1 += ink.image.header.h / 2;
        else area.y2 -= ink.image.header.h / 2;
    }
    return area;
}

static void draw_line_mask(lv_event_t *event)
{
    if (!ink.active) return;
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_draw_image_dsc_t paint;
    lv_draw_image_dsc_init(&paint);
    paint.src = &ink.image;
    paint.opa = ink.opacity;
    lv_area_t source;
    lv_obj_get_coords(ink.layer, &source);
    for (unsigned row = 0; row < (ink.split ? 2 : 1); ++row) {
        const lv_area_t area = row_area(row);
        const int edge = area.x1 + ink.edge[row];
        int left = area.x1;
        for (int band = 0; band < 5; ++band) {
            int right = band == 4 ? area.x2 : edge - INK_FEATHER + band * (2 * INK_FEATHER / 3) - 1;
            right = LV_CLAMP(area.x1 - 1, right, area.x2);
            stamp(layer, &paint, &source, left, area.y1, right, area.y2, ink.colors[band]);
            left = right + 1;
        }
    }
}

void ink_create(lv_obj_t *parent)
{
    ink.layer = box(parent, 0, 0, 1, 1, CLEAR, 0);
    lv_obj_add_event_cb(ink.layer, draw_line_mask, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_flag(ink.layer, LV_OBJ_FLAG_HIDDEN);
}

static unsigned progress(uint32_t now)
{
    const desk_music_sync_t *sync = &desk.sync;
    if (desk.usb_metrics && desk.playing && !sync->sequence && now - ink.started < 160) return 0;
    return lyric_progress(lyric_position(), ink.letters);
}

static lv_opa_t line_opacity(uint32_t now)
{
    uint32_t age = now - ink.started;
    if (!desk.motion || !desk.playing || age >= INK_FADE_MS) ink.fading = false;
    if (!ink.fading) return LV_OPA_COVER;
    unsigned remain = INK_FADE_MS - age;
    return LV_OPA_COVER - 184 * remain * remain / (INK_FADE_MS * INK_FADE_MS);
}

static void measure_rows(const desk_ink_t *mask)
{
    int rows = mask->split ? 2 : 1;
    int height = mask->height / rows;
    for (int row = 0; row < rows; ++row) {
        int left = mask->width, right = 0;
        for (int line = row * height; line < (row + 1) * height; ++line) {
            const uint8_t *pixels = mask->pixels + line * mask->width;
            for (int column = 0; column < left; ++column)
                if (pixels[column]) left = column;
            for (int column = mask->width; column > right; --column)
                if (pixels[column - 1]) right = column;
        }
        ink.left[row] = left < right ? left : 0;
        ink.right[row] = left < right ? right : mask->width;
    }
}

void ink_tick(void)
{
    if (!ink.active || panel_blocks_scene() || !lv_obj_is_visible(ink.layer)) return;
    const uint32_t now = lv_tick_get();
    const unsigned cut = progress(now);
    const lv_opa_t opacity = line_opacity(now);
    const bool repaint = ink.fresh || opacity != ink.opacity;
    ink.fresh = false;
    ink.opacity = opacity;
    for (unsigned row = 0; row < (ink.split ? 2 : 1); ++row) {
        const unsigned start = row ? ink.split * 256 : 0;
        const unsigned end = (!row && ink.split ? ink.split : ink.letters) * 256;
        const int width = ink.right[row] - ink.left[row];
        const int edge = cut <= start ? ink.left[row] - INK_FEATHER : cut >= end ? ink.right[row] + INK_FEATHER :
                         ink.left[row] + (int)((cut - start) * width / (end - start));
        const int old = ink.edge[row];
        ink.edge[row] = edge;
        if (repaint || old == edge) continue;
        lv_area_t dirty = row_area(row);
        dirty.x2 = LV_MIN(dirty.x2, dirty.x1 + LV_MAX(old, edge) + INK_FEATHER - 1);
        dirty.x1 += LV_MAX(0, LV_MIN(old, edge) - INK_FEATHER);
        lv_obj_invalidate_area(ink.layer, &dirty);
    }
    if (repaint) lv_obj_invalidate(ink.layer);
}

bool ink_update(bool focus, lv_color_t accent)
{
    const desk_ink_t *mask = &desk.lyric_ink;
    const bool ready = focus && desk.connected && desk.lyric[0] && mask->pixels && mask->width && mask->height;
    lv_obj_set_flag(ink.layer, LV_OBJ_FLAG_HIDDEN, !ready);
    if (!ready) {
        ink.active = false;
        return focus && !desk.lyric[0] && desk.title_ink.pixels;
    }
    const uint32_t now = lv_tick_get();

    const bool new_line = !ink.active || strcmp(ink.line, desk.lyric);
    if (new_line) {
        strcpy(ink.line, desk.lyric);
        ink.letters = 0;
        for (const uint8_t *letter = (const uint8_t *)ink.line; *letter; ++letter)
            if ((*letter & 0xc0) != 0x80) ++ink.letters;
        ink.started = now;
        ink.fading = desk.playing && desk.motion;
    }
    if (new_line || ink.image.data != mask->pixels || ink.image.header.w != mask->width ||
        ink.image.header.h != mask->height || ink.split != mask->split) {
        ink.active = ink.fresh = true;
        ink.split = mask->split;
        measure_rows(mask);
        lv_image_cache_drop(&ink.image);
        ink.image = (lv_image_dsc_t){
            .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = mask->width,
                       .h = mask->height, .stride = mask->width},
            .data_size = mask->width * mask->height, .data = mask->pixels
        };
        lv_obj_set_size(ink.layer, mask->width, mask->height);
        lv_obj_center(ink.layer);
    }
    const lv_color_t dim = lv_color_mix(accent, lv_color_hex(0x8095b6), 105);
    const lv_color_t lit = lv_color_mix(lv_color_white(), accent, 237);
    if (!lv_color_eq(ink.colors[0], lit) || !lv_color_eq(ink.colors[4], dim)) {
        ink.colors[0] = lit;
        ink.colors[4] = dim;
        for (int step = 1; step < 4; ++step)
            ink.colors[step] = lv_color_mix(dim, lit, step * 64);
        ink.fresh = true;
    }
    return true;
}
