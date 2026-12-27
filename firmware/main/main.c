#include "board.h"
#include "desk_ui.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "preferences.h"
#include "weather.h"
#include <string.h>
#include <stdlib.h>
#ifdef GLANCE_USB_DEBUG
#include "usb_debug.h"
#endif

static desk_model_t model;
static bool radio_ready;
static unsigned screen_sources;

static void on_action(desk_action_t action, int value, void *context)
{
    (void)context;
#ifdef GLANCE_USB_DEBUG
    if (model.usb_metrics && (action == DESK_PREVIOUS || action == DESK_PLAY_PAUSE || action == DESK_NEXT ||
        action == DESK_SET_PC_VOLUME || action == DESK_TOGGLE_PC_MUTE || action == DESK_SEEK ||
        (action >= DESK_SET_MONITOR && action <= DESK_RUN_SCENE))) {
        usb_debug_control(&model, action, value);
        desk_ui_update(&model);
        return;
    }
#endif
    if (action == DESK_FORGET_WIFI && radio_ready) {
        const radio_request_t request = {.kind = RADIO_WIFI, .op = RADIO_FORGET};
        radio_submit(&request);
    } else if (action == DESK_REFRESH_WEATHER) {
        weather_refresh();
    } else if (action == DESK_TEST_SOUND && model.audio_available) {
        board_speaker_set(model.volume, model.muted, true);
    } else if (action == DESK_SELECT_SCREEN) {
        if (app_local_action(&model, action, value)) {
            usb_screen_select(model.screen_source);
            model.screen_phase = usb_screen_status();
        }
    } else if (action == DESK_SET_BRIGHTNESS && board_brightness(value) != ESP_OK) {
        ESP_LOGW("glance", "Backlight update failed");
    } else if (app_local_action(&model, action, value)) {
        if ((action == DESK_SET_VOLUME || action == DESK_TOGGLE_MUTE) && model.audio_available)
            board_speaker_set(model.volume, model.muted, false);
        preferences_changed();
        app_clock(&model, time(NULL));
    }
    desk_ui_update(&model);
}

static bool on_radio(const radio_request_t *request, void *context)
{
    (void)context;
    if (!radio_ready || !radio_submit(request)) return false;
    if (request->op == RADIO_ENABLE || request->op == RADIO_DISABLE)
        preferences_radio_set(request->kind, request->op == RADIO_ENABLE);
    return true;
}

static void refresh(lv_timer_t *timer)
{
    (void)timer;
    static time_t last_minute;
    bool changed = false;
    if (radio_ready) {
        for (int index = 0; index < RADIO_COUNT; ++index) {
            if (!radio_poll(index, &model.radios[index])) continue;
            if (index == RADIO_WIFI) {
                strlcpy(model.saved_ssid, model.radios[index].saved_name, sizeof model.saved_ssid);
                model.wifi_saved = model.saved_ssid[0] != 0;
            }
            changed = true;
        }
    }
    if (model.screen_source != SCREEN_LOCAL) {
        screen_phase_t phase = usb_screen_status();
        if (phase != model.screen_phase) {
            model.screen_phase = phase;
            changed = true;
        }
        const uint16_t *frame = usb_screen_take();
        if (frame) {
            desk_ui_frame(frame);
            changed = true;
        }
    }
    time_t now = time(NULL);
    if (last_minute != now / 60) {
        last_minute = now / 60;
        app_clock(&model, now);
        changed = true;
    }
#ifdef GLANCE_USB_DEBUG
    for (unsigned frame = 0; frame < 6 && usb_debug_poll(&model); ++frame) {
        usb_debug_report(&model);
        changed = true;
    }
#endif
    changed |= preferences_poll(&model);
    changed |= weather_poll(&model, model.radios[RADIO_WIFI].connected);
    if (changed) desk_ui_update(&model);
#ifdef GLANCE_USB_DEBUG
    uint8_t strength = usb_debug_take_pulse();
    if (strength) desk_ui_music_pulse(strength);
#endif
}

void app_main(void)
{
    setenv("TZ", CONFIG_GLANCE_TZ, 1);
    tzset();
    app_init(&model);
    esp_err_t storage = nvs_flash_init();
    preferences_load(&model, storage == ESP_OK);
#ifdef GLANCE_USB_DEBUG
    usb_debug_init();
#endif
    screen_sources = usb_screen_init();
    model.screen_sources = screen_sources;
    model.hardware_backlight = true;
    lv_display_t *display = board_start();
    model.audio_available = board_speaker_start(model.volume, model.muted);
    ESP_ERROR_CHECK(display && board_lock() ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(lv_display_get_horizontal_resolution(display) == DESK_WIDTH &&
                    lv_display_get_vertical_resolution(display) == DESK_HEIGHT && board_touch()
                    ? ESP_OK : ESP_ERR_INVALID_STATE);
    desk_ui_init(lv_display_get_screen_active(display), board_touch(), on_action, on_radio, NULL);
    desk_ui_update(&model);
    board_unlock();
    ESP_ERROR_CHECK(board_brightness(model.brightness));
    ESP_LOGI("glance", "Glance ready: %dx%d", DESK_WIDTH, DESK_HEIGHT);

    bool ready = storage == ESP_OK && radio_init();
    weather_init();
    if (ready) {
        for (int index = 0; index < RADIO_COUNT; ++index) {
            if (!preferences_radio_enabled(index)) continue;
            const radio_request_t request = {.kind = index, .op = RADIO_ENABLE};
            radio_submit(&request);
        }
    }
    ESP_ERROR_CHECK(board_lock() ? ESP_OK : ESP_FAIL);
    radio_ready = ready;
    if (!ready) {
        ESP_LOGE("glance", "Radio unavailable; NVS: %s", esp_err_to_name(storage));
        for (int index = 0; index < RADIO_COUNT; ++index) model.radios[index].phase = RADIO_UNAVAILABLE;
        desk_ui_update(&model);
    }
    lv_timer_create(refresh, 32, NULL);
    board_unlock();
}
