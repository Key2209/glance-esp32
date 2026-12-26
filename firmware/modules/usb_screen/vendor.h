#pragma once

#include <stdbool.h>
#include <stdint.h>

bool vendor_start(void);
void vendor_stop(void);
bool vendor_mounted(void);
unsigned vendor_read(uint8_t *data, unsigned size);
