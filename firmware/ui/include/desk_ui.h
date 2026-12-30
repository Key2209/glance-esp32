#pragma once

#include "app.h"
#include "lvgl.h"

enum { DESK_WIDTH = 1024, DESK_HEIGHT = 600 };
typedef enum { DESK_HOME, DESK_COMPUTER, DESK_MUSIC, DESK_SETTINGS, DESK_PAGE_COUNT } desk_page_t;
typedef void (*desk_action_cb_t)(desk_action_t action, int value, void *context);
typedef bool (*desk_radio_cb_t)(const radio_request_t *request, void *context);
typedef enum { DESK_GAME_PS1, DESK_GAME_FLIGHT, DESK_GAME_GBA, DESK_GAME_QUAKE,
               DESK_GAME_MODE_COUNT } desk_game_mode_t;
typedef enum { DESK_GAME_STARTING, DESK_GAME_MISSING, DESK_GAME_FAILED } desk_game_result_t;
typedef desk_game_result_t (*desk_game_cb_t)(desk_game_mode_t mode, void *context);

void desk_ui_init(lv_obj_t *screen, lv_indev_t *pointer, desk_action_cb_t on_action,
                  desk_radio_cb_t on_radio, void *context);
void desk_ui_set_game_launcher(desk_game_cb_t callback);
void desk_ui_game_result(desk_game_result_t result);
void desk_ui_update(const desk_model_t *model);
void desk_ui_show(desk_page_t page);
void desk_ui_back(void);
void desk_ui_music_mode(bool lyrics, bool wide);
void desk_ui_music_pulse(uint8_t strength);
bool desk_ui_modal(void);
void desk_ui_quick(void);
void desk_ui_screen(void);
void desk_ui_frame(const uint16_t *pixels);
void desk_ui_wireless(radio_kind_t kind);
