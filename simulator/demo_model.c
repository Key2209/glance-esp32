#include "demo_model.h"
#include <stdio.h>
#include <string.h>

static const struct {
    const char *title, *artist;
    uint16_t duration;
} tracks[] = {
    {"Golden Hour", "Coastline", 254}, {"Midnight Blue", "Lunar Bay", 216}, {"Ocean Breeze", "June Park", 198}
};
enum { TRACK_COUNT = sizeof(tracks) / sizeof(tracks[0]) };

static void sample_lyrics(demo_t *demo)
{
    static const char *const lines[] = {
        "沿着海岸等风来", "有一艘船驶向天边", "夕阳轻轻落在我的肩上", "晚风把余光留在海面"
    };
    static const uint32_t colors[][2] = {
        {0x654636, 0xffd49c}, {0x31365c, 0xb3c9ff}, {0x384b53, 0xffc0b6}
    };
    desk_model_t *model = &demo->model;
    desk_music_sync_t *sync = &model->sync;
    unsigned index = demo->playhead_ms / 4500 % 4;
    sync->position_ms = demo->playhead_ms;
    sync->start_ms = demo->playhead_ms / 4500 * 4500;
    sync->end_ms = sync->start_ms + 4500;
    sync->base = colors[demo->track][0];
    sync->accent = colors[demo->track][1];
    strcpy(sync->previous, lines[(index + 3) % 4]);
    strcpy(sync->next, lines[(index + 1) % 4]);
    strcpy(model->lyric, lines[index]);
    sync->count = 0;
    for (const unsigned char *byte = (const unsigned char *)model->lyric; *byte; ++byte)
        if ((*byte & 0xc0) != 0x80) ++sync->count;
    for (unsigned letter = 0; letter < sync->count; ++letter)
        sync->offsets[letter] = 4500 * letter / sync->count;
    ++sync->sequence;
}

static void choose_track(demo_t *demo, unsigned index)
{
    demo->track = index;
    demo->model.album = index;
    strcpy(demo->model.title, tracks[index].title);
    strcpy(demo->model.artist, tracks[index].artist);
    demo->model.duration_s = tracks[index].duration;
    demo->model.position_s = 0;
    demo->playhead_ms = 0;
}

static const struct {
    const char *name, *summary;
    int code;
} forecasts[] = {
    {"clear", "晴", 0}, {"partly", "少云", 1}, {"cloudy", "多云", 2},
    {"overcast", "阴", 3}, {"fog", "雾", 45}, {"rain", "小雨", 61},
    {"snow", "中雪", 73}, {"storm", "雷雨", 95}, {"none", "暂无天气", -1}
};
enum { FORECAST_COUNT = sizeof(forecasts) / sizeof(forecasts[0]) };

bool demo_set_weather(demo_t *demo, const char *name)
{
    for (unsigned index = 0; index < FORECAST_COUNT; ++index) {
        if (strcmp(name, forecasts[index].name) != 0) continue;
        demo->weather_index = index;
        return true;
    }
    return false;
}

bool demo_set_time(demo_t *demo, const char *value)
{
    if (strlen(value) != 5 || value[2] != ':' || strspn(value, "0123456789") != 2 ||
        strspn(value + 3, "0123456789") != 2) return false;
    int hour = (value[0] - '0') * 10 + (value[1] - '0');
    int minute = (value[3] - '0') * 10 + (value[4] - '0');
    if (hour > 23 || minute > 59) return false;
    struct tm local = {.tm_year = 126, .tm_mon = 5, .tm_mday = 21, .tm_hour = hour, .tm_min = minute, .tm_isdst = -1};
    demo->fixed_time = mktime(&local);
    return demo->fixed_time != (time_t)-1;
}

static time_t demo_now(const demo_t *demo)
{
    return demo->fixed_time ? demo->fixed_time : time(NULL);
}

static void update_weather(demo_t *demo)
{
    static const int degrees[] = {24, 22, 27, 24};
    static const char *const names[] = {"上海", "杭州", "深圳", "上海"};
    desk_model_t *model = &demo->model;
    model->weather_cached = !model->radios[RADIO_WIFI].connected && model->weather != DESK_NO_WEATHER;
    if (model->weather_cached) return;
    int city = LV_CLAMP(0, model->city, 3);
    strcpy(model->location, names[city]);
    model->weather_code = forecasts[demo->weather_index].code;
    model->weather = model->weather_code < 0 ? DESK_NO_WEATHER : model->weather_code >= 51 ? DESK_RAIN : DESK_CLEAR;
    strcpy(model->weather_summary, forecasts[demo->weather_index].summary);
    if (model->weather == DESK_NO_WEATHER) return;
    model->temperature_c = model->weather_code == 73 ? -2 : degrees[city] - (model->weather == DESK_RAIN ? 7 : 0);
    const time_t now = demo_now(demo);
    strftime(model->updated, sizeof(model->updated), "%H:%M", localtime(&now));
}

static void sample_pc(demo_t *demo)
{
    desk_model_t *model = &demo->model;
    if (!model->connected) return;
    unsigned phase = demo->sample++;
    memmove(model->cpu, model->cpu + 1, DESK_SAMPLES - 1);
    memmove(model->memory, model->memory + 1, DESK_SAMPLES - 1);
    model->cpu[DESK_SAMPLES - 1] = 36 + 15 * lv_trigo_sin(phase * 32 % 360) / 32768 +
                                  11 * lv_trigo_sin(phase * 79 % 360) / 32768 + (phase % 9 == 0 ? 18 : 0);
    model->memory[DESK_SAMPLES - 1] = 59 + 8 * lv_trigo_sin(phase * 17 % 360) / 32768 + (phase / 4 % 3) * 4;
    model->desktop.down = (8800 + 3300 * lv_trigo_sin(phase * 26 % 360) / 32768 +
                           2300 * lv_trigo_sin(phase * 61 % 360) / 32768) * 1024;
    model->desktop.up = (460 + 225 * lv_trigo_sin(phase * 42 % 360) / 32768 + (phase % 5) * 47) * 1024;
    app_record_rates(model);
    model->desktop.gpu = 54 + phase / 5 % 4;
    model->desktop.fan = 1230 + (phase / 3 % 8) * 30;
    ++model->samples;
    const time_t now = demo_now(demo);
    strftime(model->sampled, sizeof(model->sampled), "%H:%M:%S", localtime(&now));
}

static void sync_pc(demo_t *demo)
{
    desk_model_t *model = &demo->model;
    bool online = model->connected;
    model->connected = model->host_available && model->paired;
    model->pc_volume_available = model->connected;
    model->desktop.valid = model->connected;
    if (!model->connected) model->samples = model->rate_samples = 0;
    model->mouse_battery = model->connected ? 76 : BATTERY_UNKNOWN;
    model->keyboard_battery = model->connected ? 18 : BATTERY_UNKNOWN;
    if (model->connected && !online) sample_pc(demo);
}

static void discover(radio_kind_t kind, radio_state_t *state)
{
    static const char *const networks[] = {"Glance Home", "Studio 5F", "Campus Lab", "Guest", "Library"};
    static const char *const devices[] = {"BLE Sensor", "Glance Tag", "Thermometer"};
    state->count = kind == RADIO_WIFI ? 5 : 3;
    for (int index = 0; index < state->count; ++index) {
        radio_peer_t *peer = &state->peers[index];
        strcpy(peer->name, kind == RADIO_WIFI ? networks[index] : devices[index]);
        peer->address[0] = index;
        peer->secured = kind == RADIO_WIFI && index < 3;
        peer->rssi = -42 - 7 * index;
    }
}

void demo_radio(demo_t *demo, const radio_request_t *request)
{
    radio_state_t *state = &demo->model.radios[request->kind];
    switch (request->op) {
        case RADIO_ENABLE: state->enabled = true; discover(request->kind, state); break;
        case RADIO_DISABLE: memset(state, 0, sizeof(*state)); break;
        case RADIO_SCAN: discover(request->kind, state); break;
        case RADIO_JOIN:
            state->current = request->peer;
            state->connected = true;
            if (request->kind == RADIO_WIFI) {
                strcpy(state->ip, "192.0.2.8");
                demo->model.wifi_saved = true;
                strcpy(demo->model.saved_ssid, state->current.name);
            }
            break;
        case RADIO_LEAVE: state->connected = false; state->ip[0] = 0; break;
        case RADIO_FORGET:
            if (request->kind == RADIO_WIFI) {
                state->connected = false;
                state->ip[0] = 0;
                demo->model.wifi_saved = false;
                demo->model.saved_ssid[0] = 0;
            }
            break;
    }
    sync_pc(demo);
    update_weather(demo);
}

void demo_action(demo_t *demo, desk_action_t action, int value)
{
    desk_model_t *model = &demo->model;
    if (!app_local_action(model, action, value)) {
        switch (action) {
            case DESK_PREVIOUS:
                if (model->connected) choose_track(demo, (demo->track + TRACK_COUNT - 1) % TRACK_COUNT);
                break;
            case DESK_PLAY_PAUSE:
                if (model->connected) model->playing = !model->playing;
                break;
            case DESK_NEXT:
                if (model->connected) choose_track(demo, (demo->track + 1) % TRACK_COUNT);
                break;
            case DESK_TOGGLE_LINK: model->host_available = !model->host_available; break;
            case DESK_NEXT_WEATHER:
                if (model->radios[RADIO_WIFI].connected) demo->weather_index = (demo->weather_index + 1) % FORECAST_COUNT;
                break;
            case DESK_SET_PC_VOLUME:
                if (model->connected) {
                    model->pc_volume = LV_CLAMP(0, value, 100);
                    model->pc_muted = false;
                }
                break;
            case DESK_TOGGLE_PC_MUTE:
                if (model->connected) model->pc_muted = !model->pc_muted;
                break;
            case DESK_SET_MONITOR: model->desktop.brightness = value; break;
            case DESK_SET_MUSIC_VOLUME: model->desktop.music = value; break;
            case DESK_SET_BROWSER_VOLUME: model->desktop.browser = value; break;
            case DESK_SET_GAME_VOLUME: model->desktop.game = value; break;
            case DESK_SET_OUTPUT: model->desktop.output = value; break;
            case DESK_RUN_SCENE:
                strcpy(model->control_result, "OK");
                demo->last_scene = value;
                break;
            case DESK_SEEK:
                if (model->connected) {
                    model->position_s = LV_CLAMP(0, value, model->duration_s);
                    demo->playhead_ms = (uint32_t)model->position_s * 1000U;
                }
                break;
            case DESK_FORGET_WIFI:
                demo_radio(demo, &(radio_request_t){.kind = RADIO_WIFI, .op = RADIO_FORGET});
                break;
            case DESK_PAIR: model->paired = model->radios[RADIO_WIFI].connected && model->host_available; break;
            case DESK_UNPAIR:
                model->paired = false;
                model->samples = 0;
                model->playing = false;
                break;
            default: break;
        }
    }
    if (action == DESK_SET_CITY || action == DESK_NEXT_WEATHER || action == DESK_REFRESH_WEATHER)
        update_weather(demo);
    sync_pc(demo);
    sample_lyrics(demo);
    app_clock(model, demo_now(demo));
}

void demo_defaults(demo_t *demo)
{
    memset(demo, 0, sizeof(*demo));
    app_init(&demo->model);
    desk_model_t *model = &demo->model;
    model->simulation = true;
    model->sunrise_minute = 6 * 60;
    model->sunset_minute = 18 * 60;
    model->clock_estimated = false;
    model->audio_available = true;
    model->pc_volume = 32;
    model->desktop = (desk_desktop_t){
        .brightness = 68, .music = 46, .browser = 72, .game = 28, .scenes = 3,
        .output = 0, .output_count = 3,
        .outputs = {"扬声器 (Realtek Audio)", "耳机 (USB Audio)", "显示器 (HDMI)"}
    };
    demo->last_scene = -1;
    model->paired = model->host_available = model->playing = true;
    model->brightness = 100;
    model->volume = 58;
    model->weather = DESK_CLEAR;
    for (int index = 0; index < RADIO_COUNT; ++index) {
        model->radios[index].enabled = true;
        discover(index, &model->radios[index]);
    }
    radio_state_t *wifi = &model->radios[RADIO_WIFI];
    wifi->current = wifi->peers[0];
    wifi->connected = true;
    model->wifi_saved = true;
    strcpy(model->saved_ssid, wifi->current.name);
    strcpy(wifi->ip, "192.0.2.8");
}

void demo_start(demo_t *demo)
{
    app_clock(&demo->model, demo_now(demo));
    update_weather(demo);
    sync_pc(demo);
    for (int index = 1; index < DESK_SAMPLES; ++index) sample_pc(demo);
    choose_track(demo, 0);
    demo->playhead_ms = 96000;
    demo->model.position_s = 96;
    sample_lyrics(demo);
}

void demo_step(demo_t *demo, uint32_t elapsed_ms)
{
    demo->model.control_result[0] = 0;
    if (demo->model.connected && demo->model.playing) {
        demo->playhead_ms += elapsed_ms;
        if (demo->playhead_ms >= (uint32_t)demo->model.duration_s * 1000U)
            choose_track(demo, (demo->track + 1) % TRACK_COUNT);
    }
    demo->model.position_s = demo->playhead_ms / 1000U;
    sample_lyrics(demo);
    app_clock(&demo->model, demo_now(demo));
    sample_pc(demo);
}
