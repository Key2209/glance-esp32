#include "components.h"
#include <string.h>

static const uint32_t palette[TONE_COUNT][2] = {
    [PAPER] = {0xF0F1F6, 0x101114}, [CARD] = {0xFFFFFF, 0x202126},
    [INK] = {0x191B21, 0xF6F7FA}, [MUTED] = {0x636773, 0xB4B7C1},
    [LINE] = {0xDFE1E9, 0x42444D}, [SOFT] = {0xF0F2F7, 0x303139},
    [SEA] = {0x006BE6, 0x53A8FF}, [FOAM] = {0xE4F0FF, 0x193C61},
    [ORANGE] = {0xF4693D, 0xFF895F}, [PEACH] = {0xFFF0E4, 0x553C3C},
    [WHITE] = {0xFFFFFF, 0xFFFFFF}, [NAV] = {0x0075F6, 0x087DF3},
    [NAV_TEXT] = {0xFFFFFF, 0xFFFFFF}, [CLOCK_INK] = {0x16343E, 0xFFF3DC},
    [SWITCH_OFF] = {0xC9CCD5, 0x51535D}
};
static lv_style_t styles[TONE_COUNT];
static bool initialized, dark;

lv_color_t color(tone_t tone)
{
    return lv_color_hex(palette[tone][dark]);
}

void theme(bool night)
{
    if (initialized && night == dark) return;
    dark = night;
    for (int index = 0; index < TONE_COUNT; ++index) {
        if (!initialized) lv_style_init(&styles[index]);
        lv_style_set_bg_color(&styles[index], color(index));
        lv_style_set_text_color(&styles[index], color(index));
    }
    if (initialized) lv_obj_report_style_change(NULL);
    initialized = true;
}

void background(lv_obj_t *obj, tone_t tone)
{
    if (!lv_color_eq(lv_obj_get_style_bg_color(obj, 0), color(tone))) lv_obj_set_style_bg_color(obj, color(tone), 0);
}

void foreground(lv_obj_t *obj, tone_t tone)
{
    if (!lv_color_eq(lv_obj_get_style_text_color(obj, 0), color(tone))) lv_obj_set_style_text_color(obj, color(tone), 0);
}

lv_obj_t *box(lv_obj_t *parent, int left, int top, int width, int height, tone_t tone, int radius)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(obj, left, top);
    lv_obj_set_size(obj, width, height);
    if (tone != CLEAR) {
        lv_obj_add_style(obj, &styles[tone], 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    }
    if (radius) lv_obj_set_style_radius(obj, radius, 0);
    return obj;
}

lv_obj_t *image(lv_obj_t *parent, int left, int top, const lv_image_dsc_t *source)
{
    lv_obj_t *obj = lv_image_create(parent);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_image_set_src(obj, source);
    lv_obj_set_pos(obj, left, top);
    return obj;
}

lv_obj_t *label(lv_obj_t *parent, int left, int middle, int width, const char *value, const lv_font_t *font, tone_t tone)
{
    lv_obj_t *obj = lv_label_create(parent);
    int height = lv_font_get_line_height(font);
    lv_obj_set_pos(obj, left, middle - height / 2 - (font == &desk_font_small || font == &desk_font_ui ? 1 : 0));
    lv_obj_set_size(obj, width, height);
    lv_obj_add_style(obj, &styles[tone], 0);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_label_set_long_mode(obj, LV_LABEL_LONG_DOT);
    lv_label_set_text(obj, value);
    return obj;
}

lv_obj_t *icon(lv_obj_t *parent, int center, int middle, const char *symbol, tone_t tone)
{
    lv_obj_t *obj = label(parent, center - 16, middle + 2, 32, symbol, &desk_font_icons, tone);
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
    return obj;
}

void text(lv_obj_t *obj, const char *value)
{
    if (strcmp(lv_label_get_text(obj), value)) lv_label_set_text(obj, value);
}

void tap(lv_obj_t *obj, lv_event_cb_t callback, int data)
{
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_opa(obj, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_set_style_opa(obj, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_add_event_cb(obj, callback, LV_EVENT_CLICKED, (void *)(intptr_t)data);
}

lv_obj_t *button(lv_obj_t *parent, int left, int top, int width, int height, const char *caption,
                 tone_t fill, tone_t ink, lv_event_cb_t callback, int data)
{
    lv_obj_t *obj = box(parent, left, top, width, height, fill, height / 2);
    if (caption) {
        lv_obj_t *title = label(obj, 0, height / 2, width, caption, &desk_font_ui, ink);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    }
    tap(obj, callback, data);
    return obj;
}

void draw_line(lv_layer_t *layer, int left, int top, int right, int bottom, int width, tone_t tone, lv_opa_t opacity)
{
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.p1 = (lv_point_precise_t){left, top};
    line.p2 = (lv_point_precise_t){right, bottom};
    line.width = width;
    line.color = color(tone);
    line.opa = opacity;
    line.round_start = line.round_end = true;
    lv_draw_line(layer, &line);
}
