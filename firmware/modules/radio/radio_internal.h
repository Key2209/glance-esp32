#pragma once

#include "radio.h"
#include "esp_timer.h"

void wifi_handle(const radio_request_t *request, radio_state_t *state);
bool wifi_step(radio_state_t *state);
void ble_handle(const radio_request_t *request, radio_state_t *state);
bool ble_step(radio_state_t *state);
void radio_publish(radio_kind_t kind);
void radio_clock_ready(void);
void glance_wifi_restore(radio_state_t *state);
