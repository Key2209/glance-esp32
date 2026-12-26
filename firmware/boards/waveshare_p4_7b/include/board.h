#pragma once

#include "lvgl.h"
#include "esp_err.h"

lv_display_t *board_start(void);
lv_indev_t *board_touch(void);
bool board_lock(void);
void board_unlock(void);
esp_err_t board_brightness(int percent);
bool board_speaker_start(int volume, bool muted);
bool board_speaker_set(int volume, bool muted, bool test);
