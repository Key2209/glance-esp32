#include "../../game/quake/quake_engine_adapter.c"
#include <assert.h>

static uint16_t buttons;
static int64_t clock_us;
static int written_frames;
static int batches;
static int waits;
int key_count, key_lastpress;
static unsigned char test_palette[768] = {
    255, 0, 0,  0, 255, 0,  0, 0, 255,  255, 255, 255,
    0, 0, 0,  255, 255, 0,  255, 0, 255,  0, 255, 255,
};
static const uint16_t colors[] = {
    0xf800, 0x07e0, 0x001f, 0xffff, 0x0000, 0xffe0, 0xf81f, 0x07ff,
};
static unsigned presented_frames;
static int test_colormap[2049] = {[2048] = 32};
static int native_int(int value) { return value; }
int (*LittleLong)(int) = native_int;
short *d_pzbuffer;
byte *host_colormap = (byte *)test_colormap;
byte *host_basepal = test_palette;
volatile dma_t *shm, sn;
int paintedtime, soundtime;

int pcsx_board_input(void) { return buttons; }
int64_t esp_timer_get_time(void) { return clock_us; }
bool pcsx_board_audio_on(void) { return true; }
void pcsx_board_audio_flush(void) {}
void Host_Shutdown(void) {}
void glance_quake_finish(const char *error) { abort(); }
void glance_quake_wait_input(void) { ++waits; }
void Key_Event(int key, qboolean down)
{
    ++key_count;
    key_lastpress = key;
}

size_t pcsx_board_audio_write(const int16_t *data, size_t frames)
{
    assert(data >= audio_ring && data + 2 * frames <= audio_ring + AUDIO_FRAMES * 2);
    written_frames += frames;
    ++batches;
    return frames;
}

int D_SurfaceCacheForRes(int width, int height)
{
    assert(width == 512 && height == 300);
    return 4096;
}

void D_InitCaches(void *buffer, int size)
{
    assert(buffer && size == 4096);
}

static byte pattern(unsigned column, unsigned row, unsigned number)
{
    return (column + 5 * row + 3 * number) & 7;
}

esp_err_t p4_lcd_present(const void *pixels, unsigned width, unsigned height, size_t pitch)
{
    const uint16_t *frame = pixels;
    assert(width == 512 && height == 300 && pitch == 1024);
    unsigned shift = presented_frames == 2 || presented_frames == 3 ? 1 : 0;
    for (unsigned row = 0; row < height; ++row)
        for (unsigned column = 0; column < width; ++column)
        {
            byte index = pattern(column, row, presented_frames);
            assert(frame[row * width + column] == colors[(index + shift) & 7]);
        }
    ++presented_frames;
    return ESP_OK;
}

static void test_video(void)
{
    unsigned char shifted[768] = {0};
    for (unsigned index = 0; index < 8; ++index)
        memcpy(shifted + 3 * index, test_palette + 3 * ((index + 1) & 7), 3);
    VID_Init(test_palette);
    assert(vid.width == 512 && vid.height == 300 && vid.rowbytes == 512);
    assert(vid.numpages == 2 && vid.fullbright == 224 && d_pzbuffer);
    byte *pages[2] = {vid.buffer, NULL};
    for (unsigned number = 0; number < 6; ++number)
    {
        if (number == 1)
        {
            pages[1] = vid.buffer;
            assert(pages[1] && pages[0] != pages[1]);
        }
        assert(vid.buffer == pages[number & 1] && vid.conbuffer == vid.buffer);
        if (number == 2)
            VID_ShiftPalette(shifted);
        if (number == 4)
            VID_SetPalette(test_palette);
        for (unsigned row = 0; row < HEIGHT; ++row)
            for (unsigned column = 0; column < WIDTH; ++column)
            {
                byte *pixel = vid.buffer + row * vid.rowbytes + column;
                assert(*pixel == (number < 2 ? 0 : pattern(column, row, number - 2)));
                *pixel = pattern(column, row, number);
            }
        VID_Update(NULL);
        assert(presented_frames == number + 1);
    }
    assert(vid.buffer == pages[0] && vid.conbuffer == vid.buffer);
    VID_Shutdown();
    heap_caps_free(rgb_frame);
    rgb_frame = NULL;
}

static void expect_key(int expected_key, int pressed)
{
    int key, down;
    assert(QG_GetKey(&down, &key));
    assert(down == pressed && key == expected_key);
}

int main(void)
{
    int down, key;
    test_video();
    buttons = PCSX_SERIAL_START;
    expect_key(K_ESCAPE, 1);
    buttons = PCSX_SERIAL_A;
    expect_key(K_ESCAPE, 0);
    expect_key(K_ENTER, 1);
    buttons = PCSX_SERIAL_B | PCSX_SERIAL_UP;
    expect_key(K_ENTER, 0);
    expect_key(K_UPARROW, 1);
    expect_key(K_CTRL, 1);
    assert(!QG_GetKey(&down, &key));
    buttons = 0;
    expect_key(K_UPARROW, 0);
    expect_key(K_CTRL, 0);
    assert(!QG_GetKey(&down, &key));
    buttons = PCSX_SERIAL_A;
    Sys_SendKeyEvents();
    assert(key_count == 0 && !waits);
    key_count = -1;
    Sys_SendKeyEvents();
    assert(key_count == 0 && key_lastpress == 'y');
    key_count = -1;
    Sys_SendKeyEvents();
    assert(key_lastpress == 0 && waits == 1);
    buttons = PCSX_SERIAL_B;
    Sys_SendKeyEvents();
    assert(key_lastpress == 0);
    key_count = -1;
    Sys_SendKeyEvents();
    assert(key_lastpress == 'n');
    assert(SNDDMA_Init());
    clock_us = 100000;
    assert(SNDDMA_GetDMAPos() == 8820);
    soundtime = AUDIO_FRAMES - 5;
    paintedtime = AUDIO_FRAMES + 3;
    SNDDMA_Submit();
    SNDDMA_Submit();
    assert(written_frames == 8 && batches == 2);
    SNDDMA_Shutdown();
    return 0;
}
