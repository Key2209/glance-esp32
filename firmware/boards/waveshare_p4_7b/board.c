#include "board.h"
#include "bsp/display.h"
#include "bsp/esp-bsp.h"
#include "esp_codec_dev.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <math.h>

lv_display_t *board_start(void)
{
    bsp_display_cfg_t config = {
        .lv_adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG(),
        .rotation = ESP_LV_ADAPTER_ROTATE_180,
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL,
        .touch_flags = { .swap_xy = 0, .mirror_x = 0, .mirror_y = 0 },
    };
    return bsp_display_start_with_config(&config);
}

lv_indev_t *board_touch(void) { return bsp_display_get_input_dev(); }
bool board_lock(void) { return bsp_display_lock(-1); }
void board_unlock(void) { bsp_display_unlock(); }
esp_err_t board_brightness(int percent) { return bsp_display_brightness_set(percent); }

typedef struct {
    int volume;
    bool muted, test;
} sound_request_t;

static QueueHandle_t sound_requests;
static esp_codec_dev_handle_t speaker;

static bool apply_volume(int volume, bool muted)
{
    return esp_codec_dev_set_out_vol(speaker, volume) == ESP_CODEC_DEV_OK &&
           esp_codec_dev_set_out_mute(speaker, muted || !volume) == ESP_CODEC_DEV_OK;
}

static void preview_tone(void)
{
    int16_t samples[220];
    const int length = 220 * 16;
    for (int offset = 0; offset < length; offset += 220) {
        for (int index = 0; index < 220; ++index) {
            float position = (float)(offset + index);
            samples[index] = (int16_t)(3800.f * sinf(position * 0.188074f) *
                                       sinf(position * 3.14159265f / length));
        }
        if (esp_codec_dev_write(speaker, samples, sizeof samples) != ESP_CODEC_DEV_OK) return;
    }
}

static void speaker_task(void *unused)
{
    (void)unused;
    sound_request_t request;
    while (xQueueReceive(sound_requests, &request, portMAX_DELAY)) {
        if (!apply_volume(request.volume, request.muted))
            ESP_LOGW("glance", "Speaker update failed");
        else if (request.test && request.volume && !request.muted)
            preview_tone();
    }
}

bool board_speaker_start(int volume, bool muted)
{
    speaker = bsp_audio_codec_speaker_init();
    esp_codec_dev_sample_info_t format = {.sample_rate = 22050, .channel = 1, .bits_per_sample = 16};
    if (!speaker || esp_codec_dev_open(speaker, &format) != ESP_CODEC_DEV_OK ||
        !apply_volume(volume, muted)) return false;
    sound_requests = xQueueCreate(1, sizeof(sound_request_t));
    return sound_requests && xTaskCreate(speaker_task, "glance_audio", 4096, NULL, 4, NULL) == pdPASS;
}

bool board_speaker_set(int volume, bool muted, bool test)
{
    sound_request_t request = {volume, muted, test};
    return sound_requests && xQueueOverwrite(sound_requests, &request) == pdTRUE;
}
