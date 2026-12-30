#pragma once

#include <stdbool.h>

typedef enum {
    GLANCE_GAME_PS1 = 0,
    GLANCE_GAME_FLIGHT = 1,
    GLANCE_GAME_GBA = 2,
    GLANCE_GAME_QUAKE = 3,
} glance_game_mode_t;

glance_game_mode_t glance_game_mode(void);
bool glance_flight_selected(void);
void glance_flight_run(void);
