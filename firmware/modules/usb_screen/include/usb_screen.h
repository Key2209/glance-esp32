#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { SCREEN_WIDTH = 1024, SCREEN_HEIGHT = 576, SCREEN_MAX_JPEG = 300000 };
typedef enum { SCREEN_LOCAL = 0, SCREEN_SERIAL = 1, SCREEN_VENDOR = 2 } screen_source_t;
typedef enum { SCREEN_WAITING, SCREEN_MOUNTED, SCREEN_LIVE, SCREEN_ERROR } screen_phase_t;

unsigned usb_screen_init(void);
void usb_screen_select(screen_source_t source);
screen_phase_t usb_screen_status(void);
const uint16_t *usb_screen_take(void);
