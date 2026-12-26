#include "usb_screen.h"
#include <stddef.h>

unsigned usb_screen_init(void)
{
    return 0;
}

void usb_screen_select(screen_source_t source)
{
    (void)source;
}

screen_phase_t usb_screen_status(void)
{
    return SCREEN_WAITING;
}

const uint16_t *usb_screen_take(void)
{
    return NULL;
}
