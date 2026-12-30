#include "quake_run.h"
#include "quakegeneric.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "pcsx_board.h"
#include "pcsx_control.h"
#include "p4_board.h"
#include "p4_console.h"

#include <stdio.h>
#include <string.h>

static const char *TAG = "glance_quake";
static StaticSemaphore_t stopped_storage;
static SemaphoreHandle_t stopped;
static const char *failure;
static bool initialized;

static bool quake_data_ready(void)
{
    FILE *file = fopen("/sdcard/id1/pak0.pak", "rb");
    if (!file)
        return false;
    unsigned char header[12];
    bool valid = fread(header, 1, sizeof(header), file) == sizeof(header) &&
            !memcmp(header, "PACK", 4);
    fclose(file);
    return valid;
}

void glance_quake_finish(const char *error)
{
    failure = error ? error : initialized ? NULL : "Quake initialization failed - check id1";
    xSemaphoreGive(stopped);
    vTaskDelete(NULL);
    for (;;)
        vTaskDelay(portMAX_DELAY);
}

void *glance_quake_arena(int *bytes)
{
    enum { MIB = 1024 * 1024 };
    size_t available = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    for (int size = 20; size >= 8; --size)
    {
        if (available < (size + 3) * MIB)
            continue;
        void *arena = heap_caps_malloc(size * MIB, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (arena)
        {
            *bytes = size * MIB;
            ESP_LOGI(TAG, "Quake arena %d MiB", size);
            return arena;
        }
    }
    glance_quake_finish("Quake needs more free PSRAM");
}

void glance_quake_wait_input(void)
{
    if (p4_console_take_game_exit())
        glance_quake_shutdown();
    vTaskDelay(1);
}

static void quake_task(void *arg)
{
    (void)arg;
    char *argv[] = {"quake", "-basedir", "/sdcard", "-noudp", "+menu_main", NULL};
    QG_Create(5, argv);
    initialized = true;
    int64_t previous = esp_timer_get_time();
    ESP_LOGI(TAG, "Quake ready, START opens the menu, MENU returns to Glance");
    while (!p4_console_take_game_exit())
    {
        int64_t now = esp_timer_get_time();
        double elapsed = (double)(now - previous) / 1000000.0;
        previous = now;
        QG_Tick(elapsed > 0.25 ? 0.25 : elapsed);
        vTaskDelay(1);
    }
    glance_quake_shutdown();
}

bool glance_quake_run(void)
{
    p4_console_set_menu_exit(true);
    if (pcsx_control_init() != ESP_OK)
        return false;
    esp_err_t board = pcsx_board_init();
    if (board != ESP_OK)
    {
        ESP_LOGE(TAG, "Board initialization failed: %s", esp_err_to_name(board));
        p4_game_return_error("Quake board init failed");
        return false;
    }
    if (!p4_sd_ready() || !quake_data_ready())
    {
        p4_game_return_error(p4_sd_ready() ? "Quake - check id1/pak0.pak" : "Quake - SD card unavailable");
        return false;
    }
    if (p4_board_virtual_pad_available())
        p4_board_set_virtual_pad(true);
    else
        ESP_LOGW(TAG, "GT911 unavailable, use serial input");

    enum { STACK_BYTES = 200 * 1024 };
    static StaticTask_t task;
    stopped = xSemaphoreCreateBinaryStatic(&stopped_storage);
    StackType_t *stack = heap_caps_malloc(STACK_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!stack || !xTaskCreateStaticPinnedToCore(quake_task, "quake", STACK_BYTES,
            NULL, 2, stack, &task, 0))
    {
        heap_caps_free(stack);
        p4_game_return_error("Quake task allocation failed");
        return false;
    }
    xSemaphoreTake(stopped, portMAX_DELAY);
    if (failure)
        p4_game_return_error(failure);
    ESP_LOGI(TAG, "Returning to Glance");
    return !failure;
}
