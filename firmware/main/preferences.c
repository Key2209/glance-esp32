#include "preferences.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include <sys/time.h>
#include <string.h>

typedef struct {
    uint8_t version, brightness, volume, muted, motion, night, twelve, city, wifi, ble;
} settings_t;

static nvs_handle_t storage;
static bool available, radios[RADIO_COUNT] = {true, false};
static int64_t save_at, checkpoint_at, pc_sync_at;
static const time_t earliest = 1704067200;
static const time_t latest = 4102444800LL;

static bool plausible(time_t value)
{
    return value >= earliest && value < latest;
}

static bool set_clock(time_t epoch)
{
    struct timeval value = {.tv_sec = epoch};
    return settimeofday(&value, NULL) == 0;
}

void preferences_load(desk_model_t *model, bool initialized)
{
    available = initialized && nvs_open("glance_prefs", NVS_READWRITE, &storage) == ESP_OK;
    settings_t saved;
    size_t size = sizeof saved;
    if (available && nvs_get_blob(storage, "controls", &saved, &size) == ESP_OK &&
        size == sizeof saved && saved.version == 1 && saved.brightness >= 15 && saved.brightness <= 100 &&
        saved.volume <= 100 && saved.city <= DESK_CHOICES && saved.muted <= 1 &&
        saved.night <= 1 && saved.motion <= 1 && saved.twelve <= 1 && saved.wifi <= 1 && saved.ble <= 1) {
        model->brightness = saved.brightness;
        model->volume = saved.volume;
        model->muted = saved.muted;
        model->motion = saved.motion;
        model->night = saved.night;
        model->twelve_hour = saved.twelve;
        model->city = saved.city;
        radios[RADIO_WIFI] = saved.wifi;
        radios[RADIO_BLE] = saved.ble;
    }
    time_t now = time(NULL);
    int64_t stamp = 0;
    if (available) nvs_get_i64(storage, "clock", &stamp);
    if (!plausible(now) && plausible(stamp)) {
        set_clock(stamp);
        model->clock_estimated = true;
    } else {
        model->clock_estimated = !plausible(now);
    }
    app_clock(model, time(NULL));
}

bool preferences_radio_enabled(radio_kind_t kind)
{
    return (unsigned)kind < RADIO_COUNT && radios[kind];
}

void preferences_radio_set(radio_kind_t kind, bool enabled)
{
    if ((unsigned)kind >= RADIO_COUNT || radios[kind] == enabled) return;
    radios[kind] = enabled;
    preferences_changed();
}

void preferences_changed(void)
{
    save_at = esp_timer_get_time() + 1200000;
}

bool preferences_flush(const desk_model_t *model)
{
    if (!available || !save_at) return true;
    settings_t data = {1, model->brightness, model->volume, model->muted, model->motion,
                       model->night, model->twelve_hour, model->city, radios[RADIO_WIFI], radios[RADIO_BLE]};
    if (nvs_set_blob(storage, "controls", &data, sizeof data) != ESP_OK || nvs_commit(storage) != ESP_OK) {
        ESP_LOGW("glance", "Unable to persist preferences");
        save_at = esp_timer_get_time() + 60000000;
        return false;
    }
    save_at = 0;
    return true;
}

void preferences_pc_clock(desk_model_t *model, time_t epoch)
{
    int64_t uptime = esp_timer_get_time();
    if (!plausible(epoch) || radio_time_synced() || uptime < pc_sync_at) return;
    time_t now = time(NULL);
    if ((model->clock_estimated || now > epoch + 2 || now < epoch - 2) && !set_clock(epoch)) return;
    pc_sync_at = uptime + 300000000LL;
    model->clock_estimated = false;
    app_clock(model, time(NULL));
}

bool preferences_poll(desk_model_t *model)
{
    int64_t uptime = esp_timer_get_time();
    time_t now = time(NULL);
    bool synced = model->clock_estimated && radio_time_synced() && plausible(now);
    if (synced) {
        model->clock_estimated = false;
        app_clock(model, now);
    }
    if (!available) return synced;
    if (save_at && uptime >= save_at) preferences_flush(model);
    if (!model->clock_estimated && plausible(now) && uptime >= checkpoint_at) {
        bool saved = nvs_set_i64(storage, "clock", now) == ESP_OK && nvs_commit(storage) == ESP_OK;
        checkpoint_at = uptime + (saved ? 3600000000LL : 60000000LL);
    }
    return synced;
}
