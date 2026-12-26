#include "radio_internal.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef struct {
    enum { STA_STARTED, STA_DISCONNECTED, STA_GOT_IP, STA_LOST_IP } kind;
    esp_ip4_addr_t ip;
    uint8_t reason;
} link_event_t;

static QueueHandle_t events;
static bool initialized, configured, sntp_ready;
static int retries;
static int64_t deadline, sntp_retry_at;

typedef struct {
    char name[RADIO_NAME_SIZE];
    char password[RADIO_KEY_SIZE];
    uint8_t secured;
} wifi_profile_t;

static wifi_profile_t pending;

static bool load_profile(wifi_profile_t *profile)
{
    nvs_handle_t storage;
    if (nvs_open("glance_net", NVS_READONLY, &storage) != ESP_OK) return false;
    size_t size = sizeof(*profile);
    esp_err_t result = nvs_get_blob(storage, "station", profile, &size);
    nvs_close(storage);
    return result == ESP_OK && size == sizeof(*profile) && profile->name[0] &&
           !profile->name[RADIO_NAME_SIZE - 1] && !profile->password[RADIO_KEY_SIZE - 1] &&
           profile->secured <= 1 && (profile->secured ? strlen(profile->password) >= 8 : !profile->password[0]);
}

static bool store_profile(const wifi_profile_t *profile)
{
    nvs_handle_t storage;
    if (nvs_open("glance_net", NVS_READWRITE, &storage) != ESP_OK) return false;
    esp_err_t result = profile ? nvs_set_blob(storage, "station", profile, sizeof(*profile))
                               : nvs_erase_key(storage, "station");
    if (!profile && result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;
    if (result == ESP_OK) result = nvs_commit(storage);
    nvs_close(storage);
    return result == ESP_OK;
}

void glance_wifi_restore(radio_state_t *state)
{
    wifi_profile_t profile = {0};
    if (load_profile(&profile)) strlcpy(state->saved_name, profile.name, sizeof(state->saved_name));
    explicit_bzero(&profile, sizeof(profile));
}

static void clock_synced(struct timeval *now)
{
    (void)now;
    radio_clock_ready();
    ESP_LOGI("glance.wifi", "SNTP synchronized");
}

static void start_sntp(void)
{
    if (sntp_ready) {
        if (esp_netif_sntp_start() == ESP_OK) {
            sntp_retry_at = 0;
            return;
        }
    } else {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(CONFIG_GLANCE_SNTP_SERVER);
        config.sync_cb = clock_synced;
        sntp_ready = esp_netif_sntp_init(&config) == ESP_OK;
        if (sntp_ready) {
            sntp_retry_at = 0;
            return;
        }
    }
    sntp_retry_at = esp_timer_get_time() + 60000000;
    ESP_LOGW("glance.wifi", "SNTP start failed");
}

static void link_changed(void *context, esp_event_base_t base, int32_t id, void *data)
{
    (void)context;
    link_event_t event = {0};
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        event.kind = STA_STARTED;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        event.kind = STA_DISCONNECTED;
        event.reason = ((wifi_event_sta_disconnected_t *)data)->reason;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        event.kind = STA_GOT_IP;
        event.ip = ((ip_event_got_ip_t *)data)->ip_info.ip;
    } else {
        event.kind = STA_LOST_IP;
    }
    xQueueOverwrite(events, &event);
}

static bool start_station(void)
{
    static bool registered;
    if (!events) events = xQueueCreate(1, sizeof(link_event_t));
    if (!events) return false;
    if (!registered) {
        if (esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_START, link_changed, NULL) != ESP_OK ||
            esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, link_changed, NULL) != ESP_OK ||
            esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, link_changed, NULL) != ESP_OK ||
            esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, link_changed, NULL) != ESP_OK ||
            !esp_netif_create_default_wifi_sta()) return false;
        registered = true;
    }
    if (!initialized) {
        wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
        config.nvs_enable = false;
        if (esp_wifi_init(&config) != ESP_OK) return false;
        initialized = true;
    }
    xQueueReset(events);
    return esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
           esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK;
}

static void scan(radio_state_t *state)
{
    static wifi_ap_record_t records[RADIO_MAX_PEERS];
    state->phase = RADIO_SCANNING;
    state->count = 0;
    radio_publish(RADIO_WIFI);
    uint16_t count = 0;
    if (esp_wifi_scan_start(NULL, true) != ESP_OK || esp_wifi_scan_get_ap_num(&count) != ESP_OK) {
        state->phase = RADIO_FAILED;
        return;
    }
    if (count > RADIO_MAX_PEERS) count = RADIO_MAX_PEERS;
    if (count && esp_wifi_scan_get_ap_records(&count, records) != ESP_OK) {
        esp_wifi_clear_ap_list();
        state->phase = RADIO_FAILED;
        return;
    }
    for (unsigned index = 0; index < count; ++index) {
        const wifi_ap_record_t *record = &records[index];
        const char *name = (const char *)record->ssid;
        if (!name[0]) continue;
        if (record->authmode != WIFI_AUTH_OPEN && record->authmode != WIFI_AUTH_WPA2_PSK &&
            record->authmode != WIFI_AUTH_WPA_WPA2_PSK && record->authmode != WIFI_AUTH_WPA3_PSK &&
            record->authmode != WIFI_AUTH_WPA2_WPA3_PSK) continue;
        bool duplicate = false;
        for (unsigned prior = 0; prior < state->count; ++prior)
            if (!strcmp(state->peers[prior].name, name)) duplicate = true;
        if (duplicate) continue;
        radio_peer_t *peer = &state->peers[state->count++];
        strlcpy(peer->name, name, sizeof(peer->name));
        peer->secured = record->authmode != WIFI_AUTH_OPEN;
        peer->rssi = record->rssi;
    }
    ESP_LOGI("glance.wifi", "Scan complete: %u networks listed", (unsigned)state->count);
    state->phase = RADIO_IDLE;
}

static void retry_later(radio_state_t *state)
{
    if (!configured) {
        explicit_bzero(&pending, sizeof(pending));
        state->phase = RADIO_FAILED;
        return;
    }
    deadline = esp_timer_get_time() + (1000000LL << retries);
    if (retries < 6) ++retries;
    state->phase = RADIO_RETRY;
}

static void connect_station(radio_state_t *state)
{
    xQueueReset(events);
    if (esp_wifi_connect() != ESP_OK) {
        retry_later(state);
        return;
    }
    state->phase = RADIO_CONNECTING;
    deadline = esp_timer_get_time() + 20000000;
}

static void join_station(const radio_peer_t *peer, const char *password, radio_state_t *state)
{
    wifi_config_t config = {0};
    wifi_profile_t saved = {0};
    const bool restore = !password && load_profile(&saved);
    if (restore && (!peer || (saved.secured == peer->secured && !strcmp(peer->name, saved.name)))) {
        memcpy(config.sta.ssid, saved.name, sizeof(config.sta.ssid));
        memcpy(config.sta.password, saved.password, sizeof(config.sta.password));
        memset(&state->current, 0, sizeof(state->current));
        strcpy(state->current.name, saved.name);
        state->current.secured = saved.secured;
    } else if (peer && password && peer->name[0] && !peer->name[RADIO_NAME_SIZE - 1] &&
               !password[RADIO_KEY_SIZE - 1] && (peer->secured ? strlen(password) >= 8 : !password[0])) {
        memcpy(config.sta.ssid, peer->name, sizeof(config.sta.ssid));
        memcpy(config.sta.password, password, sizeof(config.sta.password));
        state->current = *peer;
    } else {
        explicit_bzero(&saved, sizeof(saved));
        state->phase = RADIO_AUTH_FAILED;
        return;
    }
    explicit_bzero(&saved, sizeof(saved));
    explicit_bzero(&pending, sizeof(pending));
    config.sta.threshold.authmode = state->current.secured ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    retries = 0;
    configured = false;
    esp_err_t result = esp_wifi_set_config(WIFI_IF_STA, &config);
    explicit_bzero(&config, sizeof(config));
    if (result != ESP_OK) {
        state->phase = RADIO_FAILED;
        return;
    }
    configured = restore;
    if (!restore) {
        strcpy(pending.name, peer->name);
        strcpy(pending.password, password);
        pending.secured = peer->secured;
    }
    connect_station(state);
}

void wifi_handle(const radio_request_t *request, radio_state_t *state)
{
    if (request->op == RADIO_FORGET) {
        state->save_failed = !store_profile(NULL);
        if (state->save_failed) return;
        explicit_bzero(&pending, sizeof(pending));
        state->saved_name[0] = 0;
        configured = false;
        if (initialized) {
            esp_wifi_disconnect();
            wifi_config_t empty = {0};
            esp_wifi_set_config(WIFI_IF_STA, &empty);
        }
        state->connected = false;
        state->current = (radio_peer_t){0};
        state->ip[0] = 0;
        if (state->phase != RADIO_STARTING) state->phase = RADIO_IDLE;
        return;
    }
    if (request->op == RADIO_ENABLE && !state->enabled && state->phase != RADIO_STARTING) {
        state->phase = RADIO_STARTING;
        radio_publish(RADIO_WIFI);
        if (!start_station()) {
            state->phase = RADIO_FAILED;
            return;
        }
        deadline = esp_timer_get_time() + 5000000;
    } else if (!state->enabled) {
        return;
    } else if (request->op == RADIO_DISABLE) {
        if (esp_wifi_stop() != ESP_OK) {
            state->phase = RADIO_FAILED;
            return;
        }
        state->connected = state->enabled = false;
        explicit_bzero(&pending, sizeof(pending));
        configured = false;
        state->phase = RADIO_IDLE;
        state->count = 0;
        state->ip[0] = 0;
    } else if (request->op == RADIO_LEAVE) {
        explicit_bzero(&pending, sizeof(pending));
        if (esp_wifi_disconnect() != ESP_OK && state->connected) {
            state->phase = RADIO_FAILED;
            return;
        }
        configured = false;
        state->connected = false;
        state->ip[0] = 0;
        state->phase = RADIO_IDLE;
        wifi_config_t empty = {0};
        esp_wifi_set_config(WIFI_IF_STA, &empty);
    } else if (state->phase == RADIO_CONNECTING) {
        return;
    } else if (request->op == RADIO_SCAN) {
        if (!state->connected) configured = false;
        scan(state);
    } else if (request->op == RADIO_JOIN && !state->connected) {
        const bool saved = request->peer.secured && !request->password[0];
        join_station(&request->peer, saved ? NULL : request->password, state);
    }
}

bool wifi_step(radio_state_t *state)
{
    link_event_t event;
    int64_t now = esp_timer_get_time();
    if (state->phase == RADIO_STARTING) {
        if (xQueueReceive(events, &event, 0) && event.kind == STA_STARTED) {
            state->enabled = true;
            retries = 0;
            if (state->saved_name[0]) join_station(NULL, NULL, state);
            else scan(state);
            return true;
        }
        if (now < deadline) return false;
        ESP_LOGW("glance.wifi", "Station start timed out");
        esp_wifi_stop();
        state->phase = RADIO_FAILED;
        return true;
    }
    if (!state->enabled) return false;
    if (xQueueReceive(events, &event, 0)) {
        if (event.kind == STA_STARTED) return false;
        if (event.kind == STA_GOT_IP) {
            if (!event.ip.addr || (!configured && state->phase != RADIO_CONNECTING)) return false;
            configured = state->connected = true;
            if (pending.name[0]) {
                state->save_failed = !store_profile(&pending);
                if (!state->save_failed) strcpy(state->saved_name, pending.name);
                explicit_bzero(&pending, sizeof(pending));
            }
            retries = 0;
            snprintf(state->ip, sizeof(state->ip), IPSTR, IP2STR(&event.ip));
            state->phase = RADIO_IDLE;
            start_sntp();
        } else {
            if (!state->connected && (state->phase != RADIO_CONNECTING || event.kind == STA_LOST_IP)) return false;
            ESP_LOGW("glance.wifi", "Station link lost, reason=%u", (unsigned)event.reason);
            state->connected = false;
            state->ip[0] = 0;
            if (event.reason == WIFI_REASON_AUTH_FAIL || event.reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                event.reason == WIFI_REASON_HANDSHAKE_TIMEOUT) {
                configured = false;
                explicit_bzero(&pending, sizeof(pending));
                state->phase = RADIO_AUTH_FAILED;
            } else retry_later(state);
        }
        return true;
    }
    if (state->connected && sntp_retry_at && now >= sntp_retry_at) start_sntp();
    if (state->phase == RADIO_CONNECTING && now >= deadline) {
        esp_wifi_disconnect();
        retry_later(state);
        return true;
    }
    if (state->phase == RADIO_RETRY && now >= deadline) {
        connect_station(state);
        return true;
    }
    return false;
}
