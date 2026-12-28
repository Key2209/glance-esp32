#include "radio_internal.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#if CONFIG_ESP_HOSTED_ENABLE_BT_NIMBLE
#include "esp_hosted.h"
#endif
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include <stdio.h>
#include <string.h>

typedef enum { HOST_READY, HOST_RESET, SCAN_DONE, LINK_UP, LINK_DOWN, JOIN_FAILED } event_type_t;
typedef struct { event_type_t type; uint16_t handle; } host_event_t;
static QueueHandle_t events;
static uint8_t own_type;
static uint16_t handle;
static bool started, synced, requested;
static int64_t sync_deadline;
static radio_peer_t discoveries[RADIO_MAX_PEERS];
static uint8_t discovered;

static bool start_nimble(void)
{
#if CONFIG_ESP_HOSTED_ENABLE_BT_NIMBLE
    esp_hosted_coprocessor_fwver_t version;
    if (esp_hosted_connect_to_slave() != ESP_OK ||
        esp_hosted_get_coprocessor_fwversion(&version) != ESP_OK) return false;

    if (ESP_IDF_VERSION_VAL(version.major1, version.minor1, version.patch1) >=
        ESP_IDF_VERSION_VAL(2, 5, 2)) {
        if (esp_hosted_bt_controller_init() != ESP_OK) return false;
        if (esp_hosted_bt_controller_enable() != ESP_OK) {
            esp_hosted_bt_controller_deinit(false);
            return false;
        }
        if (nimble_port_init() == ESP_OK) return true;
        esp_hosted_bt_controller_disable();
        esp_hosted_bt_controller_deinit(false);
        return false;
    }
#endif
    return nimble_port_init() == ESP_OK;
}

static void notify(event_type_t type, uint16_t connection)
{
    host_event_t event = {.type = type, .handle = connection};
    xQueueSend(events, &event, 0);
}

static void found_peer(const struct ble_gap_disc_desc *report)
{
    bool connectable = report->event_type == BLE_HCI_ADV_RPT_EVTYPE_ADV_IND ||
                       report->event_type == BLE_HCI_ADV_RPT_EVTYPE_DIR_IND;
    unsigned index = 0;
    while (index < discovered && (report->addr.type != discoveries[index].address_type ||
           memcmp(discoveries[index].address, report->addr.val, 6))) ++index;
    if (index >= RADIO_MAX_PEERS || (index == discovered && !connectable)) return;
    radio_peer_t *peer = &discoveries[index];
    if (index == discovered) {
        ++discovered;
        peer->address_type = report->addr.type;
        memcpy(peer->address, report->addr.val, 6);
        snprintf(peer->name, sizeof(peer->name), "BLE %02X:%02X:%02X", peer->address[2],
                 peer->address[1], peer->address[0]);
    }
    peer->rssi = report->rssi;
    struct ble_hs_adv_fields fields;
    if (!ble_hs_adv_parse_fields(&fields, report->data, report->length_data) && fields.name_len) {
        size_t len = fields.name_len < sizeof(peer->name) ? fields.name_len : sizeof(peer->name) - 1;
        memcpy(peer->name, fields.name, len);
        peer->name[len] = 0;
    }
}

static int gap_event(struct ble_gap_event *event, void *context)
{
    (void)context;
    switch (event->type) {
        case BLE_GAP_EVENT_DISC: found_peer(&event->disc); break;
        case BLE_GAP_EVENT_DISC_COMPLETE: notify(SCAN_DONE, 0); break;
        case BLE_GAP_EVENT_CONNECT:
            notify(event->connect.status ? JOIN_FAILED : LINK_UP, event->connect.conn_handle);
            break;
        case BLE_GAP_EVENT_DISCONNECT: notify(LINK_DOWN, event->disconnect.conn.conn_handle); break;
        default: break;
    }
    return 0;
}

static void on_sync(void) { notify(HOST_READY, 0); }
static void on_reset(int reason) { (void)reason; notify(HOST_RESET, 0); }

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void scan(radio_state_t *state)
{
    struct ble_gap_disc_params params = { .filter_duplicates = 1, .passive = 0 };
    discovered = 0;
    state->count = 0;
    state->phase = ble_gap_disc(own_type, 5000, &params, gap_event, NULL) ? RADIO_FAILED : RADIO_SCANNING;
}

void ble_handle(const radio_request_t *request, radio_state_t *state)
{
    if (request->op == RADIO_ENABLE && !requested) {
        requested = true;
        state->phase = RADIO_STARTING;
        radio_publish(RADIO_BLE);
        sync_deadline = esp_timer_get_time() + 12000000;
        if (started) {
            if (synced) {
                state->enabled = true;
                scan(state);
            }
            return;
        }
        if (!events) events = xQueueCreate(8, sizeof(host_event_t));
        if (!events || !start_nimble()) {
            requested = false;
            state->phase = RADIO_FAILED;
            return;
        }
        started = true;
        ble_hs_cfg.sync_cb = on_sync;
        ble_hs_cfg.reset_cb = on_reset;
        nimble_port_freertos_init(host_task);
    } else if (request->op == RADIO_DISABLE && started) {
        if (synced && ((ble_gap_disc_active() && ble_gap_disc_cancel()) ||
                       (ble_gap_conn_active() && ble_gap_conn_cancel()) ||
                       (state->connected && ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM)))) {
            state->phase = RADIO_FAILED;
            return;
        }
        requested = false;
        memset(state, 0, sizeof(*state));
    } else if (requested && synced && state->phase != RADIO_SCANNING && state->phase != RADIO_CONNECTING) {
        if (request->op == RADIO_SCAN) scan(state);
        if (request->op == RADIO_JOIN && !state->connected) {
            ble_addr_t address = {.type = request->peer.address_type};
            memcpy(address.val, request->peer.address, 6);
            state->current = request->peer;
            state->phase = ble_gap_connect(own_type, &address, 10000, NULL, gap_event, NULL)
                         ? RADIO_FAILED : RADIO_CONNECTING;
        }
        if (request->op == RADIO_LEAVE && state->connected &&
            ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM)) state->phase = RADIO_FAILED;
    }
}

bool ble_step(radio_state_t *state)
{
    if (!started) return false;
    host_event_t event;
    if (!xQueueReceive(events, &event, 0)) {
        if (state->phase != RADIO_STARTING || esp_timer_get_time() < sync_deadline) return false;
        state->phase = RADIO_FAILED;
        requested = state->enabled = false;
        return true;
    }
    switch (event.type) {
        case HOST_READY:
            synced = !ble_hs_util_ensure_addr(0) && !ble_hs_id_infer_auto(0, &own_type);
            if (!requested) return false;
            requested = state->enabled = synced;
            if (synced) scan(state);
            else state->phase = RADIO_FAILED;
            break;
        case HOST_RESET:
            synced = state->enabled = state->connected = false;
            if (!requested) return false;
            state->phase = RADIO_STARTING;
            sync_deadline = esp_timer_get_time() + 12000000;
            break;
        case SCAN_DONE:
            if (!requested || state->phase != RADIO_SCANNING || ble_gap_disc_active()) return false;
            state->count = discovered;
            memcpy(state->peers, discoveries, discovered * sizeof(radio_peer_t));
            ESP_LOGI("glance.ble", "Scan complete: %u connectable devices", (unsigned)state->count);
            state->phase = RADIO_IDLE;
            break;
        case LINK_UP:
            if (!requested || state->phase != RADIO_CONNECTING) {
                ble_gap_terminate(event.handle, BLE_ERR_REM_USER_CONN_TERM);
                return false;
            }
            handle = event.handle;
            state->connected = true;
            state->phase = RADIO_IDLE;
            break;
        case LINK_DOWN:
            if (!state->connected || handle != event.handle) return false;
            state->connected = false;
            if (state->phase != RADIO_SCANNING) state->phase = RADIO_IDLE;
            break;
        case JOIN_FAILED:
            if (state->phase != RADIO_CONNECTING) return false;
            state->phase = RADIO_FAILED;
            break;
    }
    return true;
}
