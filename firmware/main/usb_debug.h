#pragma once

#include "app.h"

void usb_debug_init(void);
void usb_debug_control(desk_model_t *model, desk_action_t action, int value);
bool usb_debug_poll(desk_model_t *model);
uint8_t usb_debug_take_pulse(void);
int usb_debug_take_game(void);
void usb_debug_report(const desk_model_t *model);
