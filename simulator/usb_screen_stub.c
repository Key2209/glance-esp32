#include "usb_screen.h"
#include <stddef.h>

static screen_source_t selected;

unsigned usb_screen_init(void)
{
    return SCREEN_SERIAL | SCREEN_VENDOR;
}

void usb_screen_select(screen_source_t source)
{
    selected = source;
}

screen_phase_t usb_screen_status(void)
{
    return selected == SCREEN_LOCAL ? SCREEN_WAITING : SCREEN_MOUNTED;
}

const uint16_t *usb_screen_take(void)
{
    return NULL;
}
