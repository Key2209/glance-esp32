#pragma once

#include "radio.h"
#include "usb_screen.h"
#include <time.h>

enum { DESK_SAMPLES = 32, DESK_CHOICES = 3 };
enum { BATTERY_UNKNOWN = 101 };
enum { TRACK_W = 448, TRACK_H = 104, LYRICS_W = 336, LYRICS_H = 352,
       TRACK_PIXELS = TRACK_W * TRACK_H, MUSIC_PIXELS = TRACK_PIXELS + LYRICS_W * LYRICS_H };
enum { COVER_SIDE = 96, COVER_BYTES = COVER_SIDE * COVER_SIDE * 2, COVER_JPEG_SIDE = 320 };
enum { MEDIA_PREVIOUS = 1, MEDIA_TOGGLE = 2, MEDIA_NEXT = 4, MEDIA_SEEK = 8, MEDIA_ALL = 15 };

typedef enum {
    DESK_PREVIOUS,
    DESK_PLAY_PAUSE,
    DESK_NEXT,
    DESK_TOGGLE_LINK,
    DESK_TOGGLE_MOTION,
    DESK_NEXT_WEATHER,
    DESK_TOGGLE_NIGHT,
    DESK_TOGGLE_FORMAT,
    DESK_SET_BRIGHTNESS,
    DESK_SET_VOLUME,
    DESK_SET_CITY,
    DESK_TOGGLE_MUTE,
    DESK_PAIR,
    DESK_UNPAIR,
    DESK_SELECT_SCREEN,
    DESK_SET_PC_VOLUME,
    DESK_TOGGLE_PC_MUTE,
    DESK_SEEK,
    DESK_FORGET_WIFI,
    DESK_REFRESH_WEATHER,
    DESK_TEST_SOUND,
    DESK_SET_MONITOR,
    DESK_SET_MUSIC_VOLUME,
    DESK_SET_BROWSER_VOLUME,
    DESK_SET_GAME_VOLUME,
    DESK_SET_OUTPUT,
    DESK_RUN_SCENE
} desk_action_t;

typedef struct {
    bool valid;
    int64_t down, up;
    int gpu, fan, brightness, music, browser, game, output, output_count, scenes;
    char outputs[8][64];
} desk_desktop_t;

typedef enum { DESK_CLEAR, DESK_RAIN, DESK_NO_WEATHER, DESK_WEATHER_COUNT } desk_weather_t;

typedef struct {
    uint32_t position_ms, start_ms, end_ms, base, accent, sequence;
    char previous[193], next[193];
    uint16_t offsets[384], count;
} desk_music_sync_t;

typedef struct {
    const uint8_t *pixels;
    uint16_t width, height, split;
} desk_ink_t;

typedef struct {
    char clock[16], date[64], period[4];
    int local_minute, sunrise_minute, sunset_minute, weather_code;
    char title[96], artist[72];
    char lyric[385], control_result[16];
    desk_music_sync_t sync;
    desk_ink_t title_ink, lyric_ink;
    bool control_pending;
    bool clock_estimated, weather_cached, audio_available, wifi_saved;
    char location[96], weather_summary[48], saved_ssid[33];
    int pc_volume;
    desk_desktop_t desktop;
    int64_t rates[2][DESK_SAMPLES];
    unsigned rate_samples;
    uint8_t mouse_battery, keyboard_battery;
    bool pc_muted, pc_volume_available;
    int temperature_c;
    uint8_t cpu[DESK_SAMPLES];
    uint8_t memory[DESK_SAMPLES];
    unsigned samples;
    char sampled[12];
    char updated[12];
    int city, album;
    int brightness, volume;
    uint16_t position_s;
    uint16_t duration_s;
    bool connected;
    bool usb_metrics;
    const uint8_t *music_mask;
    const uint8_t *music_cover;
    uint16_t cover_side;
    bool media_caps;
    uint8_t media_flags;
    bool has_lyrics;
    bool paired;
    bool host_available;
    radio_state_t radios[RADIO_COUNT];
    bool simulation;
    bool muted;
    bool hardware_backlight;
    unsigned screen_sources;
    screen_source_t screen_source;
    screen_phase_t screen_phase;
    bool twelve_hour;
    bool playing;
    bool motion;
    bool night;
    desk_weather_t weather;
} desk_model_t;

static inline bool desk_media_allows(const desk_model_t *model, unsigned flag)
{
    return !model->media_caps || (model->media_flags & flag) != 0;
}

void app_init(desk_model_t *model);
void app_record_rates(desk_model_t *model);
bool app_local_action(desk_model_t *model, desk_action_t action, int value);
void app_clock(desk_model_t *model, time_t now);
