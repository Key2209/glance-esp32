#pragma once

#include "desk_ui.h"
#include "icons.h"

typedef enum {
    PAPER, CARD, INK, MUTED, LINE, SOFT, SEA, FOAM, ORANGE, PEACH, WHITE, NAV, NAV_TEXT,
    CLOCK_INK, SWITCH_OFF, TONE_COUNT, CLEAR
} tone_t;

typedef enum {
    PANEL_NONE, PANEL_QUICK, PANEL_WEATHER, PANEL_WIFI, PANEL_BLUETOOTH,
    PANEL_CITY, PANEL_SCREEN, PANEL_DROPDOWN, PANEL_DESKTOP, PANEL_GAME
} panel_t;

extern const lv_font_t desk_font_ui, desk_font_small, desk_font_bold, desk_font_title;
extern const lv_font_t desk_font_clock, desk_font_icons, desk_font_meter;
extern const lv_image_dsc_t desk_tide, desk_vinyl;
extern const lv_image_dsc_t desk_album_day, desk_album_moon, desk_album_dawn;

extern desk_model_t desk;
extern const char *const cities[];
const char *weather_city(void);
const char *weather_description(void);
extern const lv_font_t desk_font_music, desk_font_display;
extern const lv_image_dsc_t desk_play, desk_pause, desk_previous, desk_next;
bool send_radio(const radio_request_t *request);
desk_game_result_t launch_game(desk_game_mode_t mode);
void radio_toggle_click(lv_event_t *event);
lv_obj_t *radio_toggle_create(lv_obj_t *parent, int left, int middle, radio_kind_t kind);
const char *radio_caption(const radio_state_t *state);
void wireless_create(lv_obj_t *body, radio_kind_t kind);
void wireless_update(void);
bool wireless_back(void);
void wireless_close(void);
void send_action(desk_action_t action, int value);
void send_click(lv_event_t *event);
void page_click(lv_event_t *event);
void panel_click(lv_event_t *event);
void panel_open(panel_t panel);
void panel_close(void);
void panel_back(void);
bool panel_is_quick(void);
bool panel_is_dropdown(void);
bool panel_blocks_scene(void);
void panel_push(panel_t kind);
void dropdown_create(lv_obj_t *shade);
void dropdown_update(void);
void quick_create(lv_obj_t *body);
void quick_update(void);
void panel_update(void);
void connection_settings(void);
void sync_scene(void);

void theme(bool night);
lv_color_t color(tone_t tone);
void background(lv_obj_t *obj, tone_t tone);
void foreground(lv_obj_t *obj, tone_t tone);
lv_obj_t *box(lv_obj_t *parent, int left, int top, int width, int height, tone_t tone, int radius);
lv_obj_t *image(lv_obj_t *parent, int left, int top, const lv_image_dsc_t *source);
lv_obj_t *label(lv_obj_t *parent, int left, int middle, int width, const char *text, const lv_font_t *font, tone_t tone);
lv_obj_t *icon(lv_obj_t *parent, int center, int middle, const char *symbol, tone_t tone);
void text(lv_obj_t *obj, const char *value);
void tap(lv_obj_t *obj, lv_event_cb_t callback, int data);
lv_obj_t *button(lv_obj_t *parent, int left, int top, int width, int height, const char *caption,
                 tone_t fill, tone_t ink, lv_event_cb_t callback, int data);
void draw_line(lv_layer_t *layer, int left, int top, int right, int bottom, int width, tone_t tone, lv_opa_t opacity);
void home_create(lv_obj_t *page);
void home_update(void);
void home_animate(bool active);
void music_create(lv_obj_t *page);
void music_update(void);
void music_visible(bool active);
void music_open(void);
void music_close(void);
bool music_back(void);
void music_lyrics_create(lv_obj_t *parent);
void music_lyrics_layout(int left, int middle, int width, bool focus);
void music_lyrics_update(bool visible, lv_color_t accent);
void music_lyrics_tick(void);
unsigned lyric_progress(uint32_t position, unsigned letters);
uint32_t lyric_position(void);
void ink_create(lv_obj_t *parent);
void ink_backdrop(uint16_t *pixels, lv_color_t hue, lv_color_t accent);
bool ink_update(bool focus, lv_color_t accent);
void ink_tick(void);
void mini_player(lv_obj_t *page);
void music_quick_create(lv_obj_t *card);
void music_quick_update(void);
void pc_create(lv_obj_t *page);
int pc_view_index(void);
void pc_visible(bool visible);
void pc_update(void);
void desktop_create(lv_obj_t *body);
void desktop_outputs(lv_event_t *event);
void desktop_update(void);
bool desktop_back(void);
void settings_create(lv_obj_t *page);
void settings_update(void);
typedef struct {
    lv_obj_t *track, *value, *icon;
    desk_action_t action;
} level_t;
void level_create(level_t *level, lv_obj_t *parent, int left, int middle, int width, desk_action_t action);
void compact_level_create(level_t *level, lv_obj_t *parent, int middle, desk_action_t action);
void level_update(level_t *level);
lv_obj_t *toggle_create(lv_obj_t *parent, int left, int middle, desk_action_t action);
void toggle_update(lv_obj_t *toggle, bool on);
