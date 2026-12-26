#pragma once

#include "usb_screen.h"
#include <stddef.h>

typedef struct {
    uint8_t header[16];
    size_t header_used, length, received;
    uint16_t number;
} screen_packet_t;

size_t screen_packet_read(screen_packet_t *packet, uint8_t *output, const uint8_t *input, size_t size);
