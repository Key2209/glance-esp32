#include "libretro.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint16_t buttons;
static uint16_t pixels[160][240];
static unsigned frames;
static size_t samples;

static bool environment(unsigned command, void *data)
{
    if (command == RETRO_ENVIRONMENT_GET_INPUT_BITMASKS)
        return true;
    if (command == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT)
        return *(enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_RGB565;
    if (command == RETRO_ENVIRONMENT_GET_VARIABLE) {
        struct retro_variable *option = data;
        if (!strcmp(option->key, "gpsp_sound_rate"))
            option->value = "32768";
        else if (!strcmp(option->key, "gpsp_bios"))
            option->value = "builtin";
        else
            option->value = NULL;
        return option->value != NULL;
    }
    return false;
}

static void video(const void *data, unsigned width, unsigned height, size_t pitch)
{
    if (!data)
        return;
    assert(width == 240 && height == 160 && pitch >= 480);
    for (unsigned row = 0; row < height; ++row)
        memcpy(pixels[row], (const uint8_t *)data + pitch * row, 480);
    ++frames;
}

static size_t audio(const int16_t *data, size_t count)
{
    assert(data);
    samples += count;
    return count;
}

static void poll(void)
{
}

static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    if (port || device != RETRO_DEVICE_JOYPAD || index)
        return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
        return (int16_t)buttons;
    return id < 16 && (buttons & (1u << id));
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    struct retro_game_info game = {.path = argv[1]};
    retro_set_environment(environment);
    retro_set_video_refresh(video);
    retro_set_input_poll(poll);
    retro_set_input_state(input);
    retro_set_audio_sample_batch(audio);
    retro_init();
    assert(retro_load_game(&game));
    struct retro_system_av_info info;
    retro_get_system_av_info(&info);
    assert(info.timing.sample_rate == 32768);
    uint8_t *save = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    assert(save && retro_get_memory_size(RETRO_MEMORY_SAVE_RAM) >= 32768);
    for (unsigned frame = 0; frame < 80; ++frame)
        retro_run();
    assert(frames > 60 && samples > 40000);
    assert(save[0] == 0x47 && save[1] == 1);
    const uint16_t active = pixels[43][212], idle = pixels[43][196];
    assert(active != idle && pixels[78][26] == idle);
    buttons = (1 << RETRO_DEVICE_ID_JOYPAD_A) | (1 << RETRO_DEVICE_ID_JOYPAD_L);
    for (unsigned frame = 0; frame < 4; ++frame)
        retro_run();
    assert(save[2] == 1 && save[3] == 2);
    assert(pixels[78][26] == active && pixels[112][202] == active);
    uint8_t snapshot[32768];
    memcpy(snapshot, save, sizeof snapshot);
    retro_unload_game();
    assert(retro_load_game(&game));
    save = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    memcpy(save, snapshot, sizeof snapshot);
    buttons = 0;
    for (unsigned frame = 0; frame < 10; ++frame)
        retro_run();
    assert(save[0] == 0x47 && save[1] == 2 && save[2] == 1 && save[3] == 2);
    assert(pixels[43][212] == idle && pixels[43][196] == active);
    retro_unload_game();
    retro_deinit();
    printf("PASS gpSP core, %u frames, %u audio samples, A+L input and SRAM reload\n",
           frames, (unsigned)samples);
    return 0;
}
