#include "gba_run.h"

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pcsx_board.h"
#include "pcsx_control.h"
#include "pcsx_serial_protocol.h"
#include "p4_board.h"
#include "p4_console.h"
#include "p4_ui.h"
#include "p4_virtual_pad.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

/* Implemented by the small libretro frontend compiled alongside the gpSP
   component. The core itself is fetched by game/build.sh. */
extern esp_err_t gpsp_frontend_run(const char *rom_path);

static const char *TAG = "glance_gba";

enum { ROM_PATH_BYTES = 288, ROM_LIMIT = 256, ROM_ROWS = 7 };
typedef char rom_path_t[ROM_PATH_BYTES];

static int compare_roms(const void *left, const void *right)
{
    return strcasecmp(left, right);
}

static unsigned find_roms(rom_path_t *paths)
{
    static const char *const directories[] = {
        "/sdcard/roms/gba", "/sdcard/roms"
    };
    unsigned count = 0;
    for (size_t directory_index = 0;
         directory_index < sizeof directories / sizeof directories[0];
         ++directory_index) {
        unsigned start = count;
        DIR *directory = opendir(directories[directory_index]);
        if (!directory)
            continue;
        struct dirent *entry;
        while (count < ROM_LIMIT && (entry = readdir(directory)) != NULL) {
            const char *suffix = strrchr(entry->d_name, '.');
            if (entry->d_name[0] == '.' || !suffix || strcasecmp(suffix, ".gba"))
                continue;
            int written = snprintf(paths[count], ROM_PATH_BYTES, "%s/%s",
                                   directories[directory_index], entry->d_name);
            if (written <= 0 || written >= ROM_PATH_BYTES)
                continue;
            struct stat info;
            if (stat(paths[count], &info) == 0 && S_ISREG(info.st_mode) &&
                    info.st_size >= 192 && info.st_size <= 32 * 1024 * 1024)
                ++count;
        }
        closedir(directory);
        qsort(paths + start, count - start, sizeof(*paths), compare_roms);
    }
    return count;
}

static esp_err_t draw_roms(const rom_path_t *paths, unsigned count, unsigned selected)
{
    int width = p4_ui_width(), height = p4_ui_height();
    void *frame;
    size_t pitch;
    if (!p4_lcd_framebuffer(width, height, &frame, &pitch) || pitch != width * sizeof(uint16_t))
        return ESP_ERR_NO_MEM;
    uint16_t *pixels = frame;
    int left = P4_UI_PANEL_X + 8, top = P4_UI_PANEL_Y + 8;
    char title[40];
    snprintf(title, sizeof title, "GBA   /   %u of %u", selected + 1, count);
    p4_ui_fill(pixels, 0, 0, width, height, P4_UI_COLOR_PANEL);
    p4_ui_frame(pixels, P4_UI_PANEL_X, P4_UI_PANEL_Y, P4_UI_PANEL_W, P4_UI_PANEL_H,
                P4_UI_COLOR_BORDER);
    p4_ui_text(pixels, left, top, title, 36, P4_UI_COLOR_TITLE);
    unsigned first = selected / ROM_ROWS * ROM_ROWS;
    for (unsigned row = 0; row < ROM_ROWS && first + row < count; ++row) {
        int row_top = top + 24 + 20 * (int)row;
        unsigned index = first + row;
        bool active = index == selected;
        if (active)
            p4_ui_fill(pixels, left, row_top - 3, P4_UI_PANEL_W - 16, 19, P4_UI_COLOR_CURSOR);
        const char *name = strrchr(paths[index], '/') + 1;
        p4_ui_text(pixels, left + 4, row_top, active ? ">" : " ", 1, P4_UI_COLOR_PANEL);
        p4_ui_text(pixels, left + 16, row_top, name, 34,
                   active ? P4_UI_COLOR_PANEL : P4_UI_COLOR_TEXT);
    }
    p4_ui_text(pixels, left, top + 173, "D-pad: select   START: play", 36, P4_UI_COLOR_TITLE);
    return p4_lcd_present(pixels, width, height, pitch);
}

static int choose_rom(const rom_path_t *paths, unsigned count)
{
    if (count == 1)
        return 0;
    unsigned selected = 0;
    uint32_t previous = 0;
    for (;;) {
        if (draw_roms(paths, count, selected) != ESP_OK)
            return -2;
        vTaskDelay(pdMS_TO_TICKS(30));
        uint32_t buttons = (uint32_t)pcsx_board_input();
        uint32_t pressed = buttons & ~previous;
        previous = buttons;
        if (p4_console_take_game_exit() || (p4_board_virtual_input() & P4_VIRTUAL_PAD_MENU))
            return -1;
        if (pressed & (PCSX_SERIAL_START | PCSX_SERIAL_A)) {
            p4_board_virtual_pad_cancel();
            return (int)selected;
        }
        if (pressed & PCSX_SERIAL_DOWN)
            selected = (selected + 1) % count;
        else if (pressed & PCSX_SERIAL_UP)
            selected = (selected + count - 1) % count;
        else if (pressed & PCSX_SERIAL_RIGHT)
            selected = selected + ROM_ROWS < count ? selected + ROM_ROWS : count - 1;
        else if (pressed & PCSX_SERIAL_LEFT)
            selected = selected >= ROM_ROWS ? selected - ROM_ROWS : 0;
    }
}

bool glance_gba_run(void)
{
    p4_console_set_menu_exit(true);
    if (pcsx_control_init() != ESP_OK)
        return false;
    esp_err_t board = pcsx_board_init();
    if (board != ESP_OK) {
        ESP_LOGE(TAG, "Board initialization failed: %s", esp_err_to_name(board));
        return false;
    }
    if (!p4_sd_ready()) {
        p4_game_return_error("GBA SD unavailable - check FAT32");
        return false;
    }
    if (p4_board_virtual_pad_available())
        p4_board_set_virtual_pad(true);
    rom_path_t *paths = heap_caps_malloc(ROM_LIMIT * sizeof(*paths),
                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!paths) {
        p4_game_return_error("GBA list allocation failed");
        return false;
    }
    unsigned count = find_roms(paths);
    if (!count) {
        heap_caps_free(paths);
        p4_game_return_error("No valid GBA ROM - add /roms/gba/*.gba");
        return false;
    }
    int selected = choose_rom(paths, count);
    if (selected < 0) {
        heap_caps_free(paths);
        if (selected == -2)
            p4_game_return_error("GBA game list display failed");
        return false;
    }
    rom_path_t rom_path;
    strcpy(rom_path, paths[selected]);
    heap_caps_free(paths);
    ESP_LOGI(TAG, "Starting GBA ROM %s", rom_path);
    esp_err_t result = gpsp_frontend_run(rom_path);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "gpSP stopped: %s", esp_err_to_name(result));
        p4_game_return_error("GBA load failed - check ROM and SD");
        return false;
    }
    return true;
}
