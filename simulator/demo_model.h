#pragma once

#include "desk_ui.h"

typedef struct {
    desk_model_t model;
    time_t fixed_time;
    unsigned weather_index;
    unsigned track;
    uint32_t playhead_ms;
    unsigned sample;
    int last_scene;
} demo_t;

void demo_defaults(demo_t *demo);
bool demo_set_time(demo_t *demo, const char *value);
bool demo_set_weather(demo_t *demo, const char *name);
void demo_start(demo_t *demo);
void demo_radio(demo_t *demo, const radio_request_t *request);
void demo_action(demo_t *demo, desk_action_t action, int value);
void demo_step(demo_t *demo, uint32_t elapsed_ms);
