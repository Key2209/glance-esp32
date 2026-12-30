#include "quakedef.h"
#include "quakegeneric.h"
#include "quake_run.h"

#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "p4_board.h"
#include "pcsx_board.h"
#include "pcsx_serial_protocol.h"

#include <string.h>

enum { WIDTH = QUAKEGENERIC_RES_X, HEIGHT = QUAKEGENERIC_RES_Y };
static uint16_t *rgb_frame;
static uint16_t palette[256];

void QG_Init(void)
{
    rgb_frame = heap_caps_aligned_calloc(128, WIDTH * HEIGHT, sizeof(*rgb_frame),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    if (!rgb_frame)
        glance_quake_finish("Quake framebuffer allocation failed");
    QG_SetPalette(host_basepal);
}

void QG_Quit(void)
{
    heap_caps_free(rgb_frame);
    rgb_frame = NULL;
    glance_quake_finish(NULL);
}

void glance_quake_shutdown(void)
{
    Host_Shutdown();
    QG_Quit();
    glance_quake_finish(NULL);
}

void QG_SetPalette(unsigned char colors[768])
{
    for (unsigned index = 0; index < 256; ++index)
    {
        unsigned red = colors[index * 3] >> 3;
        unsigned green = colors[index * 3 + 1] >> 2;
        unsigned blue = colors[index * 3 + 2] >> 3;
        palette[index] = (uint16_t)((red << 11) | (green << 5) | blue);
    }
}

void QG_DrawFrame(void *pixels)
{
    const unsigned char *source = pixels;
    for (unsigned index = 0; index < WIDTH * HEIGHT; ++index)
        rgb_frame[index] = palette[source[index]];
    if (p4_lcd_present(rgb_frame, WIDTH, HEIGHT, WIDTH * sizeof(*rgb_frame)) != ESP_OK)
        glance_quake_finish("Quake display output failed");
}

int QG_GetKey(int *down, int *key)
{
    static const struct {
        uint16_t mask;
        int key;
    } controls[] = {
        {PCSX_SERIAL_START, K_ESCAPE}, {PCSX_SERIAL_A, K_ENTER},
        {PCSX_SERIAL_UP, K_UPARROW}, {PCSX_SERIAL_DOWN, K_DOWNARROW},
        {PCSX_SERIAL_LEFT, K_LEFTARROW}, {PCSX_SERIAL_RIGHT, K_RIGHTARROW},
        {PCSX_SERIAL_B, K_CTRL}, {PCSX_SERIAL_X, K_SPACE},
        {PCSX_SERIAL_Y, 'y'}, {PCSX_SERIAL_SELECT, K_SHIFT},
        {PCSX_SERIAL_L, ','}, {PCSX_SERIAL_R, '.'},
        {PCSX_SERIAL_L2, K_PGUP}, {PCSX_SERIAL_R2, K_PGDN},
    };
    static uint16_t held;
    uint16_t current = (uint16_t)pcsx_board_input();
    for (size_t index = 0; index < sizeof(controls) / sizeof(controls[0]); ++index)
    {
        uint16_t mask = controls[index].mask;
        if ((current ^ held) & mask)
        {
            *key = controls[index].key;
            *down = (current & mask) != 0;
            held ^= mask;
            return 1;
        }
    }
    return 0;
}

void Sys_SendKeyEvents(void)
{
    if (key_count >= 0)
        return;
    int down, key;
    key_lastpress = 0;
    if (!QG_GetKey(&down, &key))
    {
        glance_quake_wait_input();
        return;
    }
    Key_Event(key, down);
    if (!down)
        key_lastpress = 0;
    else if (key == K_ENTER)
        key_lastpress = 'y';
    else if (key == K_CTRL)
        key_lastpress = 'n';
}

void QG_GetMouseMove(int *x, int *y)
{
    *x = *y = 0;
}

void QG_GetJoyAxes(float *axes)
{
    memset(axes, 0, sizeof(float) * QUAKEGENERIC_JOY_MAX_AXES);
}

enum { AUDIO_FRAMES = 16384, SAMPLE_RATE = 44100 };
static int16_t *audio_ring;
static int64_t audio_start_us;
static int submitted;
extern int soundtime;

qboolean SNDDMA_Init(void)
{
    shm = &sn;
    memset((void *)shm, 0, sizeof(*shm));
    shm->speed = SAMPLE_RATE;
    if (!pcsx_board_audio_on())
        return false;
    audio_ring = heap_caps_calloc(AUDIO_FRAMES * 2, sizeof(*audio_ring),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!audio_ring)
        return false;
    shm->samplebits = 16;
    shm->channels = 2;
    shm->samples = AUDIO_FRAMES * 2;
    shm->soundalive = true;
    shm->gamealive = true;
    shm->submission_chunk = 1;
    shm->buffer = (unsigned char *)audio_ring;
    audio_start_us = esp_timer_get_time();
    submitted = 0;
    return true;
}

int SNDDMA_GetDMAPos(void)
{
    int64_t frames = (esp_timer_get_time() - audio_start_us) * SAMPLE_RATE / 1000000;
    shm->samplepos = (frames & (AUDIO_FRAMES - 1)) * 2;
    return shm->samplepos;
}

void SNDDMA_Submit(void)
{
    if (submitted < soundtime || submitted > paintedtime)
        submitted = soundtime;
    while (submitted < paintedtime)
    {
        int offset = submitted & (AUDIO_FRAMES - 1);
        int frames = paintedtime - submitted;
        if (frames > AUDIO_FRAMES - offset)
            frames = AUDIO_FRAMES - offset;
        size_t written = pcsx_board_audio_write(audio_ring + 2 * offset, frames);
        submitted += written;
        if (written < (size_t)frames)
            break;
    }
}

void SNDDMA_Shutdown(void)
{
    pcsx_board_audio_flush();
    heap_caps_free(audio_ring);
    audio_ring = NULL;
}
