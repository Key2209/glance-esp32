#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void flight_init(void);
bool flight_frame(uint16_t *pixels, size_t pitch, unsigned elapsed_ms,
                  bool touched, int touch_x, int touch_y);
