#pragma once

#include "app.h"

void preferences_load(desk_model_t *model, bool storage);
bool preferences_radio_enabled(radio_kind_t kind);
void preferences_radio_set(radio_kind_t kind, bool enabled);
void preferences_changed(void);
bool preferences_flush(const desk_model_t *model);
bool preferences_poll(desk_model_t *model);
void preferences_pc_clock(desk_model_t *model, time_t epoch);
