#pragma once

#include "lvgl.h"

void lake_create(lv_obj_t *parent, bool portrait);
void lake_update(bool portrait);
bool lake_snow(void);
