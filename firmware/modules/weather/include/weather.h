#pragma once

#include "app.h"

void weather_init(void);
bool weather_poll(desk_model_t *model, bool wifi_connected);
void weather_refresh(void);
