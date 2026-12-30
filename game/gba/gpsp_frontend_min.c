#define retro_get_system_info gpsp_retro_get_system_info
#define retro_get_system_av_info gpsp_retro_get_system_av_info
#define retro_init gpsp_retro_init
#define retro_deinit gpsp_retro_deinit
#define retro_set_environment gpsp_retro_set_environment
#define retro_set_video_refresh gpsp_retro_set_video_refresh
#define retro_set_audio_sample gpsp_retro_set_audio_sample
#define retro_set_audio_sample_batch gpsp_retro_set_audio_sample_batch
#define retro_set_input_poll gpsp_retro_set_input_poll
#define retro_set_input_state gpsp_retro_set_input_state
#define retro_load_game gpsp_retro_load_game
#define retro_unload_game gpsp_retro_unload_game
#define retro_run gpsp_retro_run

#include "libretro.h"

#include "esp_cache.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "p4_board.h"
#include "p4_audio_play.h"
#include "p4_console.h"
#include "p4_virtual_pad.h"
#include "pcsx_board.h"
#include "pcsx_serial_protocol.h"
#include "gpsp_memory.h"
#include "gpsp_rv32_platform.h"
#include "gpsp_save.h"
#include "gpsp_storage.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#if CONFIG_IDF_TARGET_ESP32P4 && ESP_IDF_VERSION_MAJOR >= 6
#include "esp_private/esp_cache_private.h"
#include "hal/cache_ll.h"
#endif

static const char *TAG = "glance_gba_frontend";
static uint16_t input_state;
static bool exit_requested;
static esp_err_t video_result;
static char save_path[288];
static unsigned sample_rate, audio_phase;
static int16_t previous_sample[2];

const char *gpsp_storage_save_path(void)
{
    return save_path;
}

static void *exec_alloc(size_t alignment, size_t size)
{
    if (!alignment || (alignment & (alignment - 1)) || !size)
        return NULL;
    if (alignment < 256)
        alignment = 256;
    return heap_caps_aligned_alloc(alignment, size, MALLOC_CAP_SPIRAM);
}

static void exec_free(void *code)
{
    heap_caps_free(code);
}

static bool exec_publish(void *code, size_t size)
{
    if (!code || size > UINTPTR_MAX - (uintptr_t)code)
        return false;
    if (!size)
        return true;
#if CONFIG_IDF_TARGET_ESP32P4 && ESP_IDF_VERSION_MAJOR >= 6
    uintptr_t first = (uintptr_t)code;
    size_t line = esp_cache_get_line_size_by_addr(code);
    uintptr_t limit = first + size;
    if (!line || (line & (line - 1)) || limit > UINTPTR_MAX - (line - 1))
        return false;
    first &= ~(uintptr_t)(line - 1);
    limit = (limit + line - 1) & ~(uintptr_t)(line - 1);
    esp_cache_sync_ops_enter_critical_section();
    cache_ll_l1_writeback_dcache_addr(CACHE_LL_ID_ALL, first, limit - first);
    cache_ll_l1_invalidate_icache_addr(CACHE_LL_ID_ALL, first, limit - first);
    esp_cache_sync_ops_exit_critical_section();
#else
    esp_err_t result = esp_cache_msync(code, size,
            ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA |
            ESP_CACHE_MSYNC_FLAG_UNALIGNED);
    if (result != ESP_OK)
        return false;
    result = esp_cache_msync(code, size,
            ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST |
            ESP_CACHE_MSYNC_FLAG_UNALIGNED);
    if (result != ESP_OK)
        return false;
#endif
    __asm__ volatile("fence.i" ::: "memory");
    return true;
}

static void rv32_log(gpsp_rv32_log_level level, const char *tag,
        const char *format, va_list args)
{
    char message[192];
    vsnprintf(message, sizeof message, format, args);
    if (level == GPSP_RV32_LOG_WARN)
        ESP_LOGW(tag, "%s", message);
    else
        ESP_LOGI(tag, "%s", message);
}

static const struct gpsp_rv32_platform_ops rv32_platform = {
    .exec_alloc = exec_alloc,
    .exec_free = exec_free,
    .exec_publish = exec_publish,
    .vlog = rv32_log,
};

static uint32_t map_input(uint32_t raw)
{
    static const struct {
        uint32_t source;
        unsigned target;
    } buttons[] = {
        {PCSX_SERIAL_B, RETRO_DEVICE_ID_JOYPAD_B},
        {PCSX_SERIAL_A, RETRO_DEVICE_ID_JOYPAD_A},
        {PCSX_SERIAL_X, RETRO_DEVICE_ID_JOYPAD_Y},
        {PCSX_SERIAL_Y, RETRO_DEVICE_ID_JOYPAD_X},
        {PCSX_SERIAL_L, RETRO_DEVICE_ID_JOYPAD_L},
        {PCSX_SERIAL_R, RETRO_DEVICE_ID_JOYPAD_R},
        {PCSX_SERIAL_SELECT, RETRO_DEVICE_ID_JOYPAD_SELECT},
        {PCSX_SERIAL_START, RETRO_DEVICE_ID_JOYPAD_START},
        {PCSX_SERIAL_UP, RETRO_DEVICE_ID_JOYPAD_UP},
        {PCSX_SERIAL_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN},
        {PCSX_SERIAL_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT},
        {PCSX_SERIAL_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT},
    };
    uint32_t mapped = 0;
    for (size_t index = 0; index < sizeof buttons / sizeof buttons[0]; ++index)
        if (raw & buttons[index].source)
            mapped |= 1u << buttons[index].target;
    return mapped;
}

static bool environment(unsigned command, void *data)
{
    switch (command) {
        case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
            return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE: {
            struct retro_variable *option = data;
            if (!strcmp(option->key, "gpsp_sound_rate"))
                option->value = "32768";
            else if (!strcmp(option->key, "gpsp_sound_headroom"))
                option->value = "6";
            else
                option->value = NULL;
            return option->value != NULL;
        }
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            *(bool *)data = true;
            return true;
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
            return *(const enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_RGB565;
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            *(const char **)data = "/sdcard";
            return true;
        case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
            return true;
        default:
            return false;
    }
}

static void video_refresh(const void *data, unsigned width, unsigned height,
        size_t pitch)
{
    if (!data || !width || !height || !pitch)
        return;
    video_result = p4_lcd_present(data, width, height, pitch);
    if (video_result != ESP_OK) {
        ESP_LOGE(TAG, "Video present failed: %s", esp_err_to_name(video_result));
        exit_requested = true;
    }
}

static size_t audio_sample_batch(const int16_t *data, size_t frames)
{
    if (!sample_rate || !pcsx_board_audio_on())
        return frames;
    int16_t output[256 * 2];
    size_t pending = 0;
    for (size_t frame = 0; frame < frames; ++frame) {
        const int16_t *current = data + 2 * frame;
        while (audio_phase < AUDIO_RATE) {
            for (unsigned channel = 0; channel < 2; ++channel) {
                int32_t mixed = previous_sample[channel] * (int32_t)(AUDIO_RATE - audio_phase)
                        + current[channel] * (int32_t)audio_phase;
                output[2 * pending + channel] = (int16_t)(mixed / (int32_t)AUDIO_RATE);
            }
            if (++pending == 256) {
                pcsx_board_audio_write(output, pending);
                pending = 0;
            }
            audio_phase += sample_rate;
        }
        audio_phase -= AUDIO_RATE;
        previous_sample[0] = current[0];
        previous_sample[1] = current[1];
    }
    if (pending)
        pcsx_board_audio_write(output, pending);
    return frames;
}

static void input_poll(void)
{
    uint32_t raw = (uint32_t)pcsx_board_input();
    if (p4_console_take_game_exit() || (p4_board_virtual_input() & P4_VIRTUAL_PAD_MENU))
        exit_requested = true;
    input_state = (uint16_t)map_input(raw);
}

static int16_t input_state_read(unsigned port, unsigned device, unsigned index,
        unsigned id)
{
    if (port || device != RETRO_DEVICE_JOYPAD || index)
        return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
        return (int16_t)input_state;
    return id < 16 && (input_state & (1u << id));
}

esp_err_t gpsp_frontend_run(const char *rom_path)
{
    const struct retro_game_info game = {
        .path = rom_path,
        .data = NULL,
        .size = 0,
        .meta = NULL,
    };
    struct retro_system_av_info av_info = {0};
    struct retro_system_info system = {0};

    size_t path_size = strlen(rom_path);
    if (path_size < 4 || path_size >= sizeof save_path)
        return ESP_ERR_INVALID_SIZE;
    memcpy(save_path, rom_path, path_size - 4);
    memcpy(save_path + path_size - 4, ".sav", 5);
    gpsp_rv32_set_platform(&rv32_platform);
    if (!gpsp_set_rom_buffer_limit(8))
        return ESP_ERR_NO_MEM;
    retro_set_environment(environment);
    retro_set_video_refresh(video_refresh);
    retro_set_audio_sample(NULL);
    retro_set_audio_sample_batch(audio_sample_batch);
    retro_set_input_poll(input_poll);
    retro_set_input_state(input_state_read);
    retro_get_system_info(&system);
    ESP_LOGI(TAG, "Core %s %s", system.library_name, system.library_version);
    retro_init();
    if (!retro_load_game(&game)) {
        retro_deinit();
        return ESP_FAIL;
    }
    retro_get_system_av_info(&av_info);
    if (av_info.timing.fps <= 0.0 || av_info.timing.sample_rate <= 0.0) {
        retro_unload_game();
        retro_deinit();
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t save_result = gpsp_save_start(rom_path);
    if (save_result != ESP_OK) {
        ESP_LOGE(TAG, "Save initialization failed: %s", esp_err_to_name(save_result));
        retro_unload_game();
        retro_deinit();
        return save_result;
    }
    sample_rate = (unsigned)av_info.timing.sample_rate;
    audio_phase = 0;
    memset(previous_sample, 0, sizeof previous_sample);
    exit_requested = false;
    video_result = ESP_OK;
    ESP_LOGI(TAG, "Game ready, %u Hz audio, save %s", sample_rate, save_path);
    int64_t next = esp_timer_get_time();
    int64_t period = (int64_t)(1000000.0 / av_info.timing.fps);
    if (period < 1)
        period = 1;
    while (!exit_requested) {
        int64_t now = esp_timer_get_time();
        if (now < next)
            vTaskDelay(pdMS_TO_TICKS((next - now + 999) / 1000));
        retro_run();
        gpsp_save_poll();
        next += period;
        now = esp_timer_get_time();
        if (next < now - period * 4)
            next = now;
    }
    gpsp_save_stop();
    retro_unload_game();
    retro_deinit();
    return video_result;
}
