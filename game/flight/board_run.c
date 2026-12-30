#include "board_run.h"
#include "flight.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "p4_board.h"
#include "p4_ui.h"
#include <string.h>

extern uint32_t glance_touch_position(void);
extern esp_err_t glance_flight_touch_init(void);

glance_game_mode_t glance_game_mode(void)
{
    nvs_handle_t selection;
    uint8_t mode = GLANCE_GAME_PS1;
    if (nvs_flash_init() != ESP_OK ||
        nvs_open("glance_game", NVS_READONLY, &selection) != ESP_OK)
        return GLANCE_GAME_PS1;
    esp_err_t result = nvs_get_u8(selection, "mode", &mode);
    if (result != ESP_OK) {
        uint8_t flight = 0;
        result = nvs_get_u8(selection, "flight", &flight);
        mode = flight ? GLANCE_GAME_FLIGHT : GLANCE_GAME_PS1;
    }
    nvs_close(selection);
    return result == ESP_OK && mode <= GLANCE_GAME_QUAKE ?
        (glance_game_mode_t)mode : GLANCE_GAME_PS1;
}

bool glance_flight_selected(void)
{
    return glance_game_mode() == GLANCE_GAME_FLIGHT;
}

static bool console_exit(void)
{
    static char command[24];
    static size_t length;
    uint8_t buffer[64];
    int received = usb_serial_jtag_read_bytes(buffer, sizeof buffer, 0);
    for (int index = 0; index < received; ++index) {
        uint8_t value = buffer[index];
        if (value == '\n') {
            command[length] = '\0';
            length = 0;
            if (!strcmp(command, "GL1 EXIT")) return true;
            if (!strcmp(command, "GL1 SHOT")) p4_lcd_screenshot(true);
        } else if (length < sizeof command - 1 && value != '\r') {
            command[length++] = value;
        }
    }
    return false;
}

void glance_flight_run(void)
{
    enum { WIDTH = 512, HEIGHT = 300, FRAME_US = 16667 };
    usb_serial_jtag_driver_config_t usb = {.tx_buffer_size = 4096, .rx_buffer_size = 256};
    bool console = usb_serial_jtag_driver_install(&usb) == ESP_OK;
    if (console) usb_serial_jtag_vfs_use_driver();
    if (p4_lcd_init() != ESP_OK) return;
    p4_ui_set_size(WIDTH, HEIGHT);
    if (glance_flight_touch_init() != ESP_OK) {
        ESP_LOGE("flight", "GT911 unavailable");
        return;
    }
    uint16_t *pixels = heap_caps_aligned_calloc(128, WIDTH * HEIGHT, sizeof *pixels,
                                                MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    if (!pixels) return;
    flight_init();
    int64_t previous = esp_timer_get_time(), report = previous;
    unsigned frames = 0;
    bool released = false;
    ESP_LOGI("flight", "Ready: 512x300, 2x PPA, GT911");
    for (;;) {
        int64_t start = esp_timer_get_time();
        unsigned elapsed = (start - previous + 500) / 1000;
        previous = start;
        uint32_t position = glance_touch_position();
        if (!position) released = true;
        int touch_x = (position >> 17) & 0x3fff;
        int touch_y = (position & 0xffff) >> 1;
        if (flight_frame(pixels, WIDTH * sizeof *pixels, elapsed > 80 ? 80 : elapsed,
                         released && position, touch_x, touch_y)) break;
        if (p4_lcd_menu_present(pixels) != ESP_OK) break;
        if (console && console_exit()) break;
        ++frames;
        if (start - report >= 3000000) {
            ESP_LOGI("flight", "Presented %u frames in %u ms, stack %u", frames,
                     (unsigned)((start - report) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
            report = start;
            frames = 0;
        }
        int64_t remaining = FRAME_US - (esp_timer_get_time() - start);
        vTaskDelay(remaining > 4000 ? pdMS_TO_TICKS(remaining / 1000) : 1);
    }
    ESP_LOGI("flight", "Returning to Glance");
}
