#include "preferences.h"
#include "esp_timer.h"
#include "nvs.h"
#include <assert.h>
#include <string.h>
#include <sys/time.h>

static const uint8_t valid[] = {1, 15, 100, 1, 0, 1, 1, 2, 0, 1};
static const int64_t epoch = 1704067200;
static desk_model_t model;
static int64_t uptime_us, saved_epoch;
static time_t wall;
static bool network_synced, open_error, commit_error, clock_error;
static unsigned opens, commits, control_writes, clock_writes, clock_sets;
static uint8_t controls[sizeof valid + 1], pending[sizeof valid];
static size_t controls_size;
static bool pending_controls, pending_clock;
static int64_t pending_epoch;

time_t test_time(time_t *result)
{
    if (result) *result = wall;
    return wall;
}

int test_settimeofday(const struct timeval *value, const struct timezone *zone)
{
    assert(!zone);
    ++clock_sets;
    if (clock_error) return -1;
    wall = value->tv_sec;
    return 0;
}

int64_t esp_timer_get_time(void) { return uptime_us; }
bool radio_time_synced(void) { return network_synced; }

int nvs_open(const char *name, int mode, nvs_handle_t *handle)
{
    assert(!strcmp(name, "glance_prefs") && mode == NVS_READWRITE);
    ++opens;
    *handle = 17;
    return open_error ? -1 : ESP_OK;
}

int nvs_get_blob(nvs_handle_t handle, const char *key, void *value, size_t *length)
{
    assert(handle == 17 && !strcmp(key, "controls"));
    if (!controls_size || controls_size > *length) return -1;
    memcpy(value, controls, controls_size);
    *length = controls_size;
    return ESP_OK;
}

int nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length)
{
    assert(handle == 17 && !strcmp(key, "controls") && length == sizeof pending);
    ++control_writes;
    memcpy(pending, value, length);
    pending_controls = true;
    return ESP_OK;
}

int nvs_get_i64(nvs_handle_t handle, const char *key, int64_t *value)
{
    assert(handle == 17 && !strcmp(key, "clock"));
    if (!saved_epoch) return -1;
    *value = saved_epoch;
    return ESP_OK;
}

int nvs_set_i64(nvs_handle_t handle, const char *key, int64_t value)
{
    assert(handle == 17 && !strcmp(key, "clock"));
    ++clock_writes;
    pending_epoch = value;
    pending_clock = true;
    return ESP_OK;
}

int nvs_commit(nvs_handle_t handle)
{
    assert(handle == 17);
    ++commits;
    if (commit_error) return -1;
    if (pending_controls) {
        memcpy(controls, pending, sizeof pending);
        controls_size = sizeof pending;
    }
    if (pending_clock) saved_epoch = pending_epoch;
    pending_controls = pending_clock = false;
    return ESP_OK;
}

static void boot(void)
{
    app_init(&model);
    preferences_load(&model, true);
}

static void expect_defaults(void)
{
    assert(model.brightness == 85 && model.volume == 25 && model.city == 3);
    assert(!model.muted && model.motion && !model.night && !model.twelve_hour);
    assert(preferences_radio_enabled(RADIO_WIFI) && !preferences_radio_enabled(RADIO_BLE));
}

static bool poll_at(int64_t timestamp)
{
    uptime_us = timestamp;
    return preferences_poll(&model);
}

static void missing(void)
{
    boot();
    expect_defaults();
    assert(model.clock_estimated && !strcmp(model.clock, "--:--"));
    assert(!poll_at(3600000000LL) && !commits && !clock_sets);
}

static void damaged(void)
{
    const uint8_t invalid[][2] = {{0, 2}, {1, 14}, {1, 101}, {2, 101}, {7, 4},
                                  {3, 2}, {4, 2}, {5, 2}, {6, 2}, {8, 2}, {9, 2}};
    controls_size = sizeof valid;
    for (size_t index = 0; index < sizeof invalid / sizeof invalid[0]; ++index) {
        memcpy(controls, valid, sizeof valid);
        controls[invalid[index][0]] = invalid[index][1];
        boot();
        expect_defaults();
    }
    memcpy(controls, valid, sizeof valid);
    controls_size = sizeof valid - 1;
    boot();
    expect_defaults();
    controls_size = sizeof valid + 1;
    boot();
    expect_defaults();
    assert(!commits);
}

static void restored(void)
{
    memcpy(controls, valid, sizeof valid);
    controls_size = sizeof valid;
    boot();
    assert(model.brightness == 15 && model.volume == 100 && model.city == 2);
    assert(model.muted && !model.motion && model.night && model.twelve_hour);
    assert(!preferences_radio_enabled(RADIO_WIFI) && preferences_radio_enabled(RADIO_BLE));
    assert(!preferences_radio_enabled(RADIO_COUNT));
    preferences_radio_set(RADIO_COUNT, true);
    preferences_radio_set(RADIO_WIFI, false);
    poll_at(5000000);
    assert(!commits);
}

static void debounce(void)
{
    boot();
    model.brightness = 35;
    preferences_changed();
    assert(!poll_at(1199999) && !commits);
    model.brightness = 100;
    model.volume = 0;
    preferences_changed();
    assert(!poll_at(1200000) && !commits);
    preferences_radio_set(RADIO_BLE, true);
    assert(!poll_at(2399999) && !commits);
    poll_at(2400000);
    const uint8_t expected[] = {1, 100, 0, 0, 1, 0, 0, 3, 1, 1};
    assert(controls_size == sizeof expected && !memcmp(controls, expected, sizeof expected));
    poll_at(9000000);
    assert(control_writes == 1 && commits == 1);
    boot();
    assert(model.brightness == 100 && model.volume == 0 && model.city == 3);
}

static void before_restart(void)
{
    boot();
    assert(preferences_flush(&model) && !commits);
    model.volume = 17;
    preferences_changed();
    commit_error = true;
    assert(!preferences_flush(&model) && !controls_size);
    commit_error = false;
    assert(preferences_flush(&model) && controls_size == sizeof valid);
    assert(preferences_flush(&model) && commits == 2);
    boot();
    assert(model.volume == 17);
}

static void retry(void)
{
    boot();
    preferences_changed();
    commit_error = true;
    poll_at(1200000);
    assert(commits == 1 && !controls_size);
    commit_error = false;
    poll_at(61199999);
    assert(commits == 1 && control_writes == 1);
    poll_at(61200000);
    assert(commits == 2 && control_writes == 2 && controls_size == sizeof valid);
}

static void unavailable(void)
{
    app_init(&model);
    preferences_load(&model, false);
    assert(!opens);
    open_error = true;
    boot();
    expect_defaults();
    assert(opens == 1);
    preferences_changed();
    wall = epoch;
    network_synced = true;
    assert(poll_at(1200000) && !model.clock_estimated);
    assert(!control_writes && !clock_writes && !commits);
}

static void offline(void)
{
    saved_epoch = epoch - 1;
    boot();
    assert(!clock_sets && model.clock_estimated);
    saved_epoch = 4102444800LL;
    boot();
    assert(!clock_sets && model.clock_estimated);
    saved_epoch = epoch;
    boot();
    assert(clock_sets == 1 && model.clock_estimated && !strcmp(model.clock, "00:00"));
    wall += 600;
    poll_at(3600000000LL);
    assert(!clock_writes && !commits);
    boot();
    assert(clock_sets == 1 && !model.clock_estimated && !strcmp(model.clock, "00:10"));
}

static void pc_clock(void)
{
    boot();
    preferences_pc_clock(&model, epoch - 1);
    preferences_pc_clock(&model, 4102444800LL);
    assert(!clock_sets && model.clock_estimated);
    preferences_pc_clock(&model, epoch);
    assert(clock_sets == 1 && !model.clock_estimated && !strcmp(model.clock, "00:00"));
    uptime_us = 299999999;
    preferences_pc_clock(&model, epoch + 600);
    assert(clock_sets == 1);
    uptime_us = 300000000;
    preferences_pc_clock(&model, epoch + 2);
    assert(clock_sets == 1);
    uptime_us = 600000000;
    preferences_pc_clock(&model, epoch + 3);
    assert(clock_sets == 2 && wall == epoch + 3);
}

static void failed_clock(void)
{
    clock_error = true;
    saved_epoch = epoch;
    boot();
    assert(model.clock_estimated && !strcmp(model.clock, "--:--"));
    preferences_pc_clock(&model, epoch);
    assert(model.clock_estimated && !wall && !poll_at(10) && !commits);
    clock_error = false;
    preferences_pc_clock(&model, epoch);
    assert(!model.clock_estimated && wall == epoch);
}

static void network_clock(void)
{
    boot();
    network_synced = true;
    assert(!poll_at(1) && model.clock_estimated);
    wall = epoch + 3600;
    assert(poll_at(2) && !model.clock_estimated && !strcmp(model.clock, "01:00"));
    assert(!poll_at(3) && saved_epoch == wall);
    preferences_pc_clock(&model, epoch);
    assert(!clock_sets && wall == epoch + 3600);
}

static void checkpoint(void)
{
    wall = epoch;
    boot();
    commit_error = true;
    poll_at(0);
    commit_error = false;
    poll_at(59999999);
    assert(clock_writes == 1 && !saved_epoch);
    poll_at(60000000);
    assert(clock_writes == 2 && saved_epoch == epoch);
    wall += 3600;
    poll_at(3659999999LL);
    assert(clock_writes == 2 && saved_epoch == epoch);
    poll_at(3660000000LL);
    assert(clock_writes == 3 && saved_epoch == wall);
}

int main(int argc, char **argv)
{
    const struct { const char *name; void (*run)(void); } cases[] = {
        {"missing", missing}, {"damaged", damaged}, {"restored", restored},
        {"before_restart", before_restart},
        {"debounce", debounce}, {"retry", retry}, {"unavailable", unavailable},
        {"offline", offline}, {"pc_clock", pc_clock}, {"network_clock", network_clock},
        {"checkpoint", checkpoint}, {"failed_clock", failed_clock}
    };
    assert(argc == 2);
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; ++index) {
        if (strcmp(cases[index].name, argv[1])) continue;
        cases[index].run();
        return 0;
    }
    return 2;
}
