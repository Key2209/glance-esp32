#include "radio_internal.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_event.h"
#include "esp_netif.h"
#include <strings.h>
#include <stdatomic.h>

static atomic_bool synced;

void radio_clock_ready(void)
{
    atomic_store(&synced, true);
}

bool radio_time_synced(void)
{
    return atomic_load(&synced);
}

static QueueHandle_t requests;
static QueueHandle_t updates[RADIO_COUNT];
static radio_state_t states[RADIO_COUNT];

void radio_publish(radio_kind_t kind)
{
    xQueueOverwrite(updates[kind], &states[kind]);
}

static void radio_task(void *unused)
{
    (void)unused;
#if CONFIG_GLANCE_WIFI
    glance_wifi_restore(&states[RADIO_WIFI]);
    radio_publish(RADIO_WIFI);
#endif
#if !CONFIG_GLANCE_WIFI
    states[RADIO_WIFI].phase = RADIO_UNAVAILABLE;
    radio_publish(RADIO_WIFI);
#endif
#if !CONFIG_GLANCE_BLE
    states[RADIO_BLE].phase = RADIO_UNAVAILABLE;
    radio_publish(RADIO_BLE);
#endif
    while (true) {
        radio_request_t request;
        if (xQueueReceive(requests, &request, pdMS_TO_TICKS(60))) {
#if CONFIG_GLANCE_WIFI
            if (request.kind == RADIO_WIFI) wifi_handle(&request, &states[RADIO_WIFI]);
#endif
#if CONFIG_GLANCE_BLE
            if (request.kind == RADIO_BLE) ble_handle(&request, &states[RADIO_BLE]);
#endif
            radio_publish(request.kind);
            explicit_bzero(&request, sizeof(request));
        }
#if CONFIG_GLANCE_WIFI
        if (wifi_step(&states[RADIO_WIFI])) radio_publish(RADIO_WIFI);
#endif
#if CONFIG_GLANCE_BLE
        if (ble_step(&states[RADIO_BLE])) radio_publish(RADIO_BLE);
#endif
    }
}

bool radio_init(void)
{
    if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK) return false;
    requests = xQueueCreate(4, sizeof(radio_request_t));
    for (int index = 0; index < RADIO_COUNT; ++index) {
        updates[index] = xQueueCreate(1, sizeof(radio_state_t));
        if (!updates[index]) return false;
    }
    return requests && xTaskCreate(radio_task, "glance_radio", 8192, NULL, 4, NULL) == pdPASS;
}

bool radio_submit(const radio_request_t *request)
{
    return request && (unsigned)request->kind < RADIO_COUNT &&
           xQueueSend(requests, request, 0) == pdTRUE;
}

bool radio_poll(radio_kind_t kind, radio_state_t *state)
{
    return xQueueReceive(updates[kind], state, 0) == pdTRUE;
}
