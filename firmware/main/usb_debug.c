#include "usb_debug.h"
#include "preferences.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "driver/uart.h"
#if CONFIG_IDF_TARGET_ESP32P4
#include "driver/jpeg_decode.h"
#endif
#include "soc/uart_pins.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char session[9];
static unsigned sequence;
static int64_t received_us;
static int64_t music_us;
static unsigned song_sequence, song_check;
static bool song_changed;
static uint8_t *music[2];
static uint8_t *covers[2];
static const uint8_t *cached_cover;
static uint16_t cached_side;
static bool jpeg_available, requested_jpeg;
static char cached_id[9], requested_id[9];
enum { INK_WIDTH = 768, INK_HEIGHT = 240, INK_MAX_RUNS = 15000, INK_BUFFERS = 4 };
static uint8_t *ink_buffers[INK_BUFFERS];
static desk_ink_t next_ink;
static unsigned accepted_ink;
enum { MAX_LINE = 49152, MAX_JPEG = 24000, JPEG_BYTES = COVER_JPEG_SIDE * COVER_JPEG_SIDE * 2 };
_Static_assert(MAX_LINE > INK_MAX_RUNS * 2 + 80, "INK frame exceeds input buffer");
_Static_assert(MAX_LINE > COVER_BYTES * 2 + 64, "ART frame exceeds input buffer");
_Static_assert(MAX_LINE > MAX_JPEG * 2 + 64, "ARTJ frame exceeds input buffer");
typedef struct {
    char *line;
    size_t length;
    bool invalid;
    uint8_t buffer[512];
    int cursor, available;
} input_t;
static input_t inputs[2];
static int active = -1;
static unsigned control_id;
static unsigned sys_sequence;
static int64_t sys_us;
static unsigned battery_sequence;
static int64_t battery_us;
static unsigned desktop_sequence;
static int64_t desktop_us;
static bool queued;
static int queued_value;
static desk_action_t queued_action;
static int64_t control_us;
static bool status_changed;
static uint8_t pulse;
static unsigned pulse_count;
static int game_request = -1;

int usb_debug_take_game(void)
{
    int request = game_request;
    game_request = -1;
    return request;
}

uint8_t usb_debug_take_pulse(void)
{
    uint8_t strength = pulse;
    pulse = 0;
    return strength;
}

static void reply(const char *format, ...)
{
    char message[112];
    va_list args;
    va_start(args, format);
    int size = vsnprintf(message, sizeof message, format, args);
    va_end(args);
    if (size <= 0 || size >= sizeof message) return;
    if (active == 1) uart_write_bytes(UART_NUM_0, message, size);
    else if (active == 0) fputs(message, stdout);
}

#if CONFIG_IDF_TARGET_ESP32P4
static jpeg_decoder_handle_t decoder;

static bool init_jpeg(void)
{
    const jpeg_decode_memory_alloc_cfg_t output = {.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER};
    const jpeg_decode_engine_cfg_t config = {.timeout_ms = 50};
    size_t allocated;
    for (unsigned index = 0; index < 2; ++index)
        covers[index] = jpeg_alloc_decoder_mem(JPEG_BYTES, &output, &allocated);
    if (covers[0] && covers[1] && jpeg_new_decoder_engine(&config, &decoder) == ESP_OK) return true;
    for (unsigned index = 0; index < 2; ++index) heap_caps_free(covers[index]);
    return false;
}

static bool decode_cover(const uint8_t *data, size_t length, uint8_t *pixels)
{
    const jpeg_decode_cfg_t format = {
        .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
        .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
        .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
    };
    jpeg_decode_picture_info_t info;
    uint32_t written = 0;
    return length >= 64 && data[0] == 0xff && data[1] == 0xd8 &&
           data[length - 2] == 0xff && data[length - 1] == 0xd9 &&
           jpeg_decoder_get_info(data, length, &info) == ESP_OK &&
           info.width == COVER_JPEG_SIDE && info.height == COVER_JPEG_SIDE &&
           jpeg_decoder_process(decoder, &format, data, length, pixels, JPEG_BYTES, &written) == ESP_OK &&
           written == JPEG_BYTES;
}
#endif

void usb_debug_init(void)
{
    for (unsigned index = 0; index < 2; ++index)
        inputs[index].line = heap_caps_malloc(MAX_LINE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#if CONFIG_IDF_TARGET_ESP32P4
    jpeg_available = init_jpeg();
#endif
    for (unsigned index = 0; index < 2; ++index) {
        music[index] = heap_caps_malloc(MUSIC_PIXELS, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!jpeg_available)
            covers[index] = heap_caps_malloc(COVER_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    ESP_ERROR_CHECK(inputs[0].line && inputs[1].line && music[0] && music[1] &&
                    covers[0] && covers[1] ? ESP_OK : ESP_ERR_NO_MEM);
    usb_serial_jtag_driver_config_t config = {.rx_buffer_size = 32768, .tx_buffer_size = 2048};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&config));
    usb_serial_jtag_vfs_use_driver();
    const uart_config_t serial = {
        .baud_rate = 921600, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &serial));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_0, U0TXD_GPIO_NUM, U0RXD_GPIO_NUM, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 32768, 2048, 0, NULL, 0));
}

void usb_debug_control(desk_model_t *model, desk_action_t action, int value)
{
    if (!model->connected || !sequence ||
        esp_timer_get_time() - received_us > 5000000) return;
    if ((action == DESK_PREVIOUS && !desk_media_allows(model, MEDIA_PREVIOUS)) ||
        (action == DESK_PLAY_PAUSE && !desk_media_allows(model, MEDIA_TOGGLE)) ||
        (action == DESK_NEXT && !desk_media_allows(model, MEDIA_NEXT)) ||
        (action == DESK_SEEK && !desk_media_allows(model, MEDIA_SEEK))) return;
    const desk_desktop_t *desktop = &model->desktop;
    bool level = action >= DESK_SET_MONITOR && action <= DESK_SET_GAME_VOLUME;
    if (action >= DESK_SET_MONITOR && action <= DESK_RUN_SCENE &&
        (!desktop->valid || esp_timer_get_time() - desktop_us > 5000000)) return;
    if (model->control_pending) {
        if (action == DESK_SET_PC_VOLUME || action == DESK_SEEK || level) {
            queued = true;
            queued_action = action;
            queued_value = value;
        }
        return;
    }
    char verb[24];
    switch (action) {
        case DESK_PLAY_PAUSE: strcpy(verb, "TOGGLE"); break;
        case DESK_PREVIOUS: strcpy(verb, "PREV"); break;
        case DESK_NEXT: strcpy(verb, "NEXT"); break;
        case DESK_SET_PC_VOLUME:
            if (!model->pc_volume_available || (unsigned)value > 100) return;
            snprintf(verb, sizeof verb, "VOL %d", value);
            break;
        case DESK_TOGGLE_PC_MUTE:
            if (!model->pc_volume_available) return;
            snprintf(verb, sizeof verb, "MUTE %u", model->pc_muted ? 0U : 1U);
            break;
        case DESK_SEEK:
            if (!model->duration_s || (unsigned)value > model->duration_s) return;
            snprintf(verb, sizeof verb, "SEEK %d", value);
            break;
        case DESK_SET_MONITOR:
        case DESK_SET_MUSIC_VOLUME:
        case DESK_SET_BROWSER_VOLUME:
        case DESK_SET_GAME_VOLUME: {
            const char *verbs[] = {"BRIGHT", "MUSICVOL", "WEBVOL", "GAMEVOL"};
            const int levels[] = {desktop->brightness, desktop->music, desktop->browser, desktop->game};
            int index = action - DESK_SET_MONITOR;
            if ((unsigned)value > 100 || (unsigned)levels[index] > 100) return;
            snprintf(verb, sizeof verb, "%s %d", verbs[index], value);
            break;
        }
        case DESK_SET_OUTPUT:
            if (value < 0 || value >= desktop->output_count) return;
            snprintf(verb, sizeof verb, "OUTPUT %d", value);
            break;
        case DESK_RUN_SCENE:
            if ((unsigned)value > 1 || !(desktop->scenes & (1 << value))) return;
            snprintf(verb, sizeof verb, "SCENE %d", value);
            break;
        default: return;
    }
    model->control_pending = true;
    model->control_result[0] = 0;
    control_us = esp_timer_get_time();
    reply("GL1 KEY %s %u %s\n", session, ++control_id, verb);
}

static void reset_track(desk_model_t *model)
{
    model->music_cover = NULL;
    model->cover_side = 0;
    model->media_caps = false;
    model->media_flags = 0;
    if (queued && queued_action == DESK_SEEK) queued = false;
}

static void clear_media(desk_model_t *model)
{
    requested_id[0] = 0;
    model->title_ink = model->lyric_ink = next_ink = (desk_ink_t){0};
    accepted_ink = 0;
    reset_track(model);
    memset(&model->sync, 0, sizeof model->sync);
    model->sync.base = 0x273b52;
    model->sync.accent = 0xa4e6d6;
    model->title[0] = model->artist[0] = model->lyric[0] = 0;
    model->music_mask = NULL;
    model->playing = model->has_lyrics = false;
    model->position_s = model->duration_s = 0;
}

static int nibble(char byte)
{
    if (byte >= '0' && byte <= '9') return byte - '0';
    if (byte >= 'a' && byte <= 'f') return 10 + byte - 'a';
    return -1;
}

static bool accept_song(const char *frame, desk_model_t *model)
{
    unsigned number, mode, check, position, duration, playing;
    char tag[9];
    int offset = 0;
    if (!session[0] || !sequence || !model->connected ||
        sscanf(frame, "GL1 SONG %8[0-9a-f] %9u %1u %5u %5u %1u %5u %n",
               tag, &number, &mode, &position, &duration, &playing, &check, &offset) != 7 ||
        !offset || strcmp(tag, session) || !number || number <= song_sequence ||
        mode > 2 || position > duration || duration > 65535 || playing > 1 || check > 65535) return false;

    const char *encoded = frame + offset;
    uint8_t *pixels = model->music_mask == music[0] ? music[1] : music[0];
    unsigned written = 0, actual = 0;
    while (*encoded) {
        int high = nibble(encoded[0]), low = nibble(encoded[1]);
        if (high < 0 || low < 0) return false;
        unsigned run = high * 16 + low, length = (run & 63) + 1;
        if (length > MUSIC_PIXELS - written) return false;
        memset(pixels + written, (run >> 6) * 85, length);
        written += length;
        actual = (actual * 31 + run) & 65535;
        encoded += 2;
    }
    if (actual != check || written != (mode ? MUSIC_PIXELS : 0) || number > sequence) return false;
    requested_id[0] = 0;
    if (!mode || !model->music_mask || memcmp(model->music_mask, pixels, TRACK_PIXELS))
        clear_media(model);
    song_sequence = number;
    song_check = actual;
    music_us = esp_timer_get_time();
    model->music_mask = mode ? pixels : NULL;
    model->has_lyrics = mode == 2;
    model->position_s = position;
    model->duration_s = duration;
    model->playing = playing;
    song_changed = true;
    return true;
}

static bool valid_text(const uint8_t *bytes, size_t size)
{
    while (size) {
        unsigned lead = *bytes++;
        --size;
        if (lead < 32 || lead == 127) return false;
        if (lead < 128) continue;
        if (lead < 0xc2 || lead > 0xf4) return false;
        unsigned count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        if (size < count || (lead == 0xe0 && *bytes < 0xa0) || (lead == 0xed && *bytes >= 0xa0) ||
            (lead == 0xf0 && *bytes < 0x90) || (lead == 0xf4 && *bytes >= 0x90)) return false;
        size -= count;
        while (count--) if ((*bytes++ & 0xc0) != 0x80) return false;
    }
    return true;
}

static bool desktop_number(const char **cursor, int64_t minimum, int64_t maximum, int64_t *number)
{
    const char *start = *cursor;
    if (minimum == -1 && !strncmp(start, "-1 ", 3)) {
        *number = -1;
        *cursor += 3;
        return true;
    }
    if (*start < '0' || *start > '9' || (*start == '0' && start[1] != ' ')) return false;
    int64_t value = 0;
    while (**cursor >= '0' && **cursor <= '9') {
        value = value * 10 + *(*cursor)++ - '0';
        if (value > maximum) return false;
    }
    if (value < minimum || **cursor != ' ') return false;
    ++*cursor;
    *number = value;
    return true;
}

static bool accept_desktop(const char *fields, desk_model_t *model)
{
    if (!model->connected || desktop_sequence >= sequence || strncmp(fields, session, 8) ||
        fields[8] != ' ') return false;
    fields += 9;
    const int64_t rate_limit = 999999999999LL;
    int64_t number, check, values[11];
    const int64_t limits[] = {rate_limit, rate_limit, 150, 100000, 101, 101, 101, 101, 7, 8, 3};
    if (!desktop_number(&fields, sequence, sequence, &number)) return false;
    for (unsigned index = 0; index < 11; ++index) {
        int minimum = index < 4 || index == 8 ? -1 : 0;
        if (!desktop_number(&fields, minimum, limits[index], &values[index])) return false;
    }
    if (values[8] >= values[9] || !desktop_number(&fields, 0, 65535, &check)) return false;
    static desk_desktop_t next;
    next = (desk_desktop_t){
        .valid = true, .down = values[0], .up = values[1], .gpu = values[2], .fan = values[3],
        .brightness = values[4], .music = values[5], .browser = values[6], .game = values[7],
        .output = values[8], .output_count = values[9], .scenes = values[10]
    };
    if (!next.output_count) {
        if (strcmp(fields, "-")) return false;
        ++fields;
    }
    int actual = 0, index = 0;
    size_t used = 0;
    while (*fields) {
        int high = nibble(fields[0]), low = nibble(fields[1]);
        if (high < 0 || low < 0 || index >= next.output_count || used >= sizeof next.outputs[0]) return false;
        fields += 2;
        unsigned byte = high * 16 + low;
        actual = (actual * 31 + byte) & 65535;
        next.outputs[index][used++] = (char)byte;
        if (!byte) {
            if (used < 2 || !valid_text((const uint8_t *)next.outputs[index], used - 1)) return false;
            ++index;
            used = 0;
        }
    }
    if (index != next.output_count || used || actual != check) return false;
    desktop_sequence = number;
    desktop_us = esp_timer_get_time();
    model->desktop = next;
    app_record_rates(model);
    status_changed = true;
    reply("GL1 DESKACK %s %u\n", session, desktop_sequence);
    return true;
}

static bool accept_text(const char *line, desk_model_t *model)
{
    char tag[9];
    unsigned number, position, duration, playing, check;
    int offset = 0;
    if (!model->connected || sscanf(line, "GL1 TEXT %8[0-9a-f] %9u %5u %5u %1u %5u %n",
         tag, &number, &position, &duration, &playing, &check, &offset) != 6 || !offset ||
         strcmp(tag, session) || number <= song_sequence || number > sequence ||
         position > duration || duration > 65535 || playing > 1 || check > 65535) return false;
    char canonical[80];
    if (snprintf(canonical, sizeof canonical, "GL1 TEXT %s %u %u %u %u %u ", session, number,
                 position, duration, playing, check) != offset || strncmp(line, canonical, offset)) return false;
    static uint8_t payload[sizeof model->title + sizeof model->artist + sizeof model->lyric];
    size_t length = 0, start = 0, field = 0;
    unsigned actual = 0;
    const size_t limits[] = {sizeof model->title, sizeof model->artist, sizeof model->lyric};
    size_t starts[3];
    for (const char *encoded = line + offset; *encoded; encoded += 2) {
        int high = nibble(encoded[0]), low = nibble(encoded[1]);
        if (high < 0 || low < 0 || length == sizeof payload || field == 3) return false;
        unsigned byte = high * 16 + low;
        payload[length++] = byte;
        actual = (actual * 31 + byte) & 65535;
        if (length - start > limits[field]) return false;
        if (!byte) {
            if (!valid_text(payload + start, length - start - 1)) return false;
            starts[field++] = start;
            start = length;
        }
    }
    if (field != 3 || !payload[0] || actual != check) return false;
    requested_id[0] = 0;
    if (model->music_mask || strcmp(model->title, (char *)payload) ||
        strcmp(model->artist, (char *)payload + starts[1]))
        clear_media(model);
    else if (strcmp(model->lyric, (char *)payload + starts[2])) {
        model->lyric_ink = next_ink.pixels && !strcmp(model->sync.next, (char *)payload + starts[2])
            ? next_ink : (desk_ink_t){0};
        next_ink = (desk_ink_t){0};
        model->sync.sequence = model->sync.position_ms = 0;
        model->sync.start_ms = model->sync.end_ms = 0;
        model->sync.previous[0] = model->sync.next[0] = 0;
        model->sync.count = 0;
    }
    strcpy(model->title, (char *)payload);
    strcpy(model->artist, (char *)payload + starts[1]);
    strcpy(model->lyric, (char *)payload + starts[2]);
    accepted_ink = 0;
    model->has_lyrics = model->lyric[0] != 0;
    model->position_s = position;
    model->duration_s = duration;
    model->playing = playing;
    song_sequence = number;
    song_check = actual;
    music_us = esp_timer_get_time();
    song_changed = true;
    return true;
}

static bool current_media(const desk_model_t *model, const char *tag, unsigned number)
{
    return model->connected && (model->title[0] || model->music_mask) && song_sequence &&
           number == song_sequence && !strcmp(session, tag) && esp_timer_get_time() - music_us <= 5000000;
}

static unsigned lyric_offset(const uint8_t *bytes)
{
    return bytes[0] | ((unsigned)bytes[1] << 8);
}

static bool accept_sync(char *line, desk_model_t *model)
{
    desk_music_sync_t *sync = &model->sync;
    char tag[9], canonical[80];
    unsigned number, position, start, end, base, accent, check;
    int offset = 0;
    if (!model->title[0] || model->music_mask ||
        sscanf(line, "GL1 SYNC %8[0-9a-f] %9u %8u %8u %8u %6x %6x %5u %n",
               tag, &number, &position, &start, &end, &base, &accent, &check, &offset) != 8 ||
        !offset || !current_media(model, tag, number) || number == sync->sequence ||
        position > 65535000 || position / 1000 != model->position_s || end > 65535000 ||
        check > 65535 || ((start || end) && (start >= end || position < start || position > end))) return false;
    if (snprintf(canonical, sizeof canonical, "GL1 SYNC %s %u %u %u %u %06x %06x %u ",
                 tag, number, position, start, end, base, accent, check) != offset ||
        strncmp(line, canonical, offset)) return false;

    uint8_t *payload = (uint8_t *)line + offset;
    size_t length = 0;
    unsigned actual = 0;
    const size_t limit = sizeof sync->previous + sizeof sync->next + sizeof sync->offsets;
    for (const char *encoded = line + offset; *encoded; encoded += 2) {
        int high = nibble(encoded[0]), low = nibble(encoded[1]);
        if (high < 0 || low < 0 || length == limit) return false;
        uint8_t byte = high * 16 + low;
        payload[length++] = byte;
        actual = (actual * 31 + byte) & 65535;
    }
    if (actual != check) return false;
    const uint8_t *separator = memchr(payload, 0, length);
    if (!separator || (size_t)(separator - payload) >= sizeof sync->previous ||
        !valid_text(payload, separator - payload)) return false;
    const uint8_t *next = separator + 1;
    separator = memchr(next, 0, payload + length - next);
    if (!separator || (size_t)(separator - next) >= sizeof sync->next ||
        !valid_text(next, separator - next)) return false;

    const uint8_t *times = separator + 1;
    const size_t bytes = payload + length - times;
    if (bytes) {
        size_t characters = 0;
        for (const uint8_t *text = (const uint8_t *)model->lyric; *text; ++text)
            if ((*text & 0xc0) != 0x80) ++characters;
        if (!end || bytes != 2 * characters || bytes > sizeof sync->offsets) return false;
        unsigned last = 0;
        for (size_t index = 0; index < bytes; index += 2) {
            unsigned value = lyric_offset(times + index);
            if (value < last || value >= end - start) return false;
            last = value;
        }
    }
    sync->sequence = number;
    sync->position_ms = position;
    sync->start_ms = start;
    sync->end_ms = end;
    sync->base = base;
    sync->accent = accent;
    strcpy(sync->previous, (const char *)payload);
    if (strcmp(sync->next, (const char *)next)) next_ink = (desk_ink_t){0};
    strcpy(sync->next, (const char *)next);
    sync->count = bytes / 2;
    for (size_t index = 0; index < sync->count; ++index)
        sync->offsets[index] = lyric_offset(times + 2 * index);
    status_changed = true;
    return true;
}

static void request_ink(const char *line, const desk_model_t *model)
{
    char tag[9], extra, canonical[40];
    unsigned number;
    if (!model->title[0] || model->music_mask ||
        sscanf(line, "GL1 INKQ %8[0-9a-f] %9u%c", tag, &number, &extra) != 2 ||
        !current_media(model, tag, number)) return;
    snprintf(canonical, sizeof canonical, "GL1 INKQ %s %u", session, number);
    if (strcmp(canonical, line)) return;
    unsigned flags = model->title_ink.pixels ? 0 : 1;
    if (model->lyric[0] && !model->lyric_ink.pixels) flags |= 2;
    if (model->sync.sequence == number && model->sync.next[0] && !next_ink.pixels) flags |= 4;
    reply("GL1 INKREQ %s %u %u\n", session, number, flags);
}

static uint8_t *ink_staging(const desk_model_t *model)
{
    for (unsigned index = 0; index < INK_BUFFERS; ++index) {
        if (!ink_buffers[index])
            ink_buffers[index] = heap_caps_malloc(INK_WIDTH * INK_HEIGHT, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        uint8_t *pixels = ink_buffers[index];
        if (pixels && pixels != model->title_ink.pixels && pixels != model->lyric_ink.pixels &&
            pixels != next_ink.pixels) return pixels;
    }
    return NULL;
}

static bool accept_ink(const char *line, desk_model_t *model)
{
    char tag[9], role, canonical[80];
    unsigned number, width, height, split, text_check, check;
    int offset = 0;
    if (!model->title[0] || model->music_mask ||
        sscanf(line, "GL1 INK %8[0-9a-f] %9u %c %3u %3u %3u %5u %5u %n",
               tag, &number, &role, &width, &height, &split, &text_check, &check, &offset) != 8 ||
        !offset || !current_media(model, tag, number) || !width || width > INK_WIDTH || width % 4 ||
        !height || height > INK_HEIGHT || (split && height % 2) || text_check > 65535 || check > 65535)
        return false;
    if (snprintf(canonical, sizeof canonical, "GL1 INK %s %u %c %u %u %u %u %u ",
                 session, number, role, width, height, split, text_check, check) != offset ||
        strncmp(line, canonical, offset)) return false;
    const char *text;
    desk_ink_t *target;
    unsigned flag;
    if (role == 'T' && !split) {
        flag = 1;
        text = model->title;
        target = &model->title_ink;
    } else if (role == 'L') {
        flag = 2;
        text = model->lyric;
        target = &model->lyric_ink;
    } else if (role == 'N' && model->sync.sequence == number) {
        flag = 4;
        text = model->sync.next;
        target = &next_ink;
    } else return false;
    if (accepted_ink & flag) return false;

    unsigned characters = 0, actual = 0;
    for (const uint8_t *byte = (const uint8_t *)text; *byte; ++byte) {
        actual = (actual * 31 + *byte) & 65535;
        if ((*byte & 0xc0) != 0x80) ++characters;
    }
    if (actual != text_check || split >= characters) return false;
    const char *encoded = line + offset;
    const size_t length = strlen(encoded);
    if (!length || length % 2 || length > INK_MAX_RUNS * 2) return false;
    uint8_t *pixels = ink_staging(model);
    if (!pixels) return false;
    unsigned written = 0;
    actual = 0;
    for (size_t index = 0; index < length; index += 2) {
        int high = nibble(encoded[index]), low = nibble(encoded[index + 1]);
        if (high < 0 || low < 0) return false;
        unsigned run = high * 16 + low, count = (run & 63) + 1;
        if (count > width * height - written) return false;
        memset(pixels + written, (run >> 6) * 85, count);
        written += count;
        actual = (actual * 31 + run) & 65535;
    }
    if (actual != check || written != width * height) return false;
    accepted_ink |= flag;
    reply("GL1 INKACK %s %u %c %u\n", session, number, role, text_check);
    if (target->pixels && target->width == width && target->height == height && target->split == split &&
        !memcmp(target->pixels, pixels, written)) return false;
    *target = (desk_ink_t){.pixels = pixels, .width = width, .height = height, .split = split};
    if (role == 'N') return false;
    status_changed = true;
    return true;
}

static bool accept_caps(const char *line, desk_model_t *model)
{
    char tag[9], id[9], extra, canonical[64];
    unsigned number, flags;
    if (sscanf(line, "GL1 CAPS %8[0-9a-f] %9u %2u %8[0-9a-f]%c", tag, &number, &flags, id, &extra) != 4 ||
        strlen(id) != 8 || flags > MEDIA_ALL || !current_media(model, tag, number)) return false;
    snprintf(canonical, sizeof canonical, "GL1 CAPS %s %u %u %s", tag, number, flags, id);
    if (strcmp(canonical, line)) return false;
    model->media_caps = true;
    model->media_flags = flags;
    if (!strcmp(id, "00000000")) {
        model->music_cover = NULL;
        model->cover_side = 0;
        requested_id[0] = 0;
    } else if (cached_cover && !strcmp(cached_id, id)) {
        model->music_cover = cached_cover;
        model->cover_side = cached_side;
        requested_id[0] = 0;
    } else {
        model->music_cover = NULL;
        model->cover_side = 0;
        strcpy(requested_id, id);
        requested_jpeg = jpeg_available && number == model->sync.sequence;
        reply("GL1 %s %s %u %s\n", requested_jpeg ? "NEEDJ" : "NEED", session, number, id);
    }
    status_changed = true;
    return true;
}

static bool accept_art(char *line, desk_model_t *model, bool jpeg)
{
    char tag[9], id[9], canonical[64];
    unsigned number, check;
    int offset = 0;
    const char *fields = line + (jpeg ? 9 : 8);
    if (!requested_id[0] || (jpeg && !requested_jpeg) ||
        sscanf(fields, "%8[0-9a-f] %9u %8[0-9a-f] %5u %n", tag, &number, id, &check, &offset) != 4 ||
        !offset || check > 65535 || strcmp(requested_id, id) || !current_media(model, tag, number)) return false;
    if (snprintf(canonical, sizeof canonical, "%s %u %s %u ", tag, number, id, check) != offset ||
        strncmp(fields, canonical, offset)) return false;
    const char *encoded = fields + offset;
    const size_t length = strlen(encoded);
    if (!length || length % 2 || (jpeg ? length > MAX_JPEG * 2 : length != COVER_BYTES * 2)) return false;
    uint8_t *pixels = cached_cover == covers[0] ? covers[1] : covers[0];
    uint8_t *data = jpeg ? (uint8_t *)line : pixels;
    unsigned actual = 0;
    for (size_t index = 0; index < length / 2; ++index) {
        int high = nibble(encoded[2 * index]), low = nibble(encoded[2 * index + 1]);
        if (high < 0 || low < 0) return false;
        unsigned byte = high * 16 + low;
        data[index] = byte;
        actual = (actual * 31 + byte) & 65535;
    }
    if (actual != check) return false;
#if CONFIG_IDF_TARGET_ESP32P4
    if (jpeg && !decode_cover(data, length / 2, pixels)) {
        requested_jpeg = false;
        reply("GL1 NEED %s %u %s\n", session, number, id);
        return false;
    }
#endif
    strcpy(cached_id, id);
    cached_side = jpeg ? COVER_JPEG_SIDE : COVER_SIDE;
    model->cover_side = cached_side;
    cached_cover = pixels;
    model->music_cover = cached_cover;
    requested_id[0] = 0;
    status_changed = true;
    reply("GL1 ARTACK %s %u %s\n", session, number, id);
    return true;
}

static bool accept_line(char *line, desk_model_t *model, int source)
{
    char tag[9], extra;
    if (!source) {
        static const char *const game_commands[] = {
            "GL1 GAME PS1", "GL1 GAME FLIGHT", "GL1 GAME GBA", "GL1 GAME QUAKE"
        };
        for (int mode = 0; mode < 4; ++mode) {
            if (!strcmp(line, game_commands[mode])) {
                game_request = mode;
                return false;
            }
        }
    }
    if (!source && !strcmp(line, "GL1 HEALTH")) {
        const radio_state_t *wifi = &model->radios[RADIO_WIFI];
        printf("GL1 HEALTH wifi=%u phase=%u seen=%u online=%u saved=%u clock=%u audio=%u usb=%u pc_audio=%u weather=%u cache=%u sntp=%u cover=%u flags=%u sync=%u timed=%u offsets=%u jpeg=%u cover_side=%u pulses=%u playing=%u base=%06x accent=%06x mouse=%u keyboard=%u ink_title=%u ink_line=%u ink_next=%u dma_largest=%u uptime_s=%u"
               " desk=%u down=%lld up=%lld gpu=%d fan=%d brightness=%d outputs=%d output=%d scenes=%d\n",
               wifi->enabled, wifi->phase, wifi->count, wifi->connected, model->wifi_saved, !model->clock_estimated,
               model->audio_available, model->connected, model->pc_volume_available,
               model->weather != DESK_NO_WEATHER, model->weather_cached, radio_time_synced(),
               model->music_cover != NULL, (unsigned)model->media_flags, (unsigned)model->sync.sequence,
               model->sync.end_ms != 0, (unsigned)model->sync.count, jpeg_available, (unsigned)model->cover_side,
               pulse_count, model->playing, (unsigned)model->sync.base, (unsigned)model->sync.accent,
               (unsigned)model->mouse_battery, (unsigned)model->keyboard_battery,
               model->title_ink.pixels != NULL, model->lyric_ink.pixels != NULL, next_ink.pixels != NULL,
               (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT),
               (unsigned)(esp_timer_get_time() / 1000000), model->desktop.valid,
               (long long)model->desktop.down, (long long)model->desktop.up, model->desktop.gpu,
               model->desktop.fan, model->desktop.brightness, model->desktop.output_count,
               model->desktop.output, model->desktop.scenes);
        return false;
    }
    if (!strncmp(line, "GL1 HELLO ", 10) && strlen(line) == 18 &&
        sscanf(line + 10, "%8[0-9a-f]", tag) == 1 && strlen(tag) == 8) {
        if (source != active && model->connected && esp_timer_get_time() - received_us <= 5000000) return false;
        if (source != active || strcmp(tag, session) != 0) {
            active = source;
            pulse = pulse_count = 0;
            strcpy(session, tag);
            sequence = 0;
            song_sequence = 0;
            control_id = 0;
            sys_sequence = 0;
            battery_sequence = 0;
            desktop_sequence = 0;
            model->samples = model->rate_samples = 0;
            model->desktop = (desk_desktop_t){0};
            model->mouse_battery = model->keyboard_battery = BATTERY_UNKNOWN;
            queued = model->pc_volume_available = false;
            model->control_pending = model->connected = false;
            model->control_result[0] = 0;
            cached_cover = NULL;
            clear_media(model);
            status_changed = true;
        }
        reply("GL1 READY %s\n", session);
        return status_changed;
    }
    if (active != source || !session[0]) return false;
    if (!strncmp(line, "GL1 PULSE ", 10)) {
        unsigned strength = 0;
        if (!model->connected || !model->playing || !model->title[0] ||
            line[10] < '1' || line[10] > '9' || strlen(line + 10) > 3) return false;
        for (const char *digit = line + 10; *digit; ++digit) {
            if (*digit < '0' || *digit > '9') return false;
            strength = strength * 10 + *digit - '0';
        }
        if (strength <= 255) {
            if (strength > pulse) pulse = strength;
            ++pulse_count;
        }
        return false;
    }
    if (!strncmp(line, "GL1 SONG ", 9)) return accept_song(line, model);
    if (!strncmp(line, "GL1 TEXT ", 9)) return accept_text(line, model);
    if (!strncmp(line, "GL1 SYNC ", 9)) return accept_sync(line, model);
    if (!strncmp(line, "GL1 INKQ ", 9)) {
        request_ink(line, model);
        return false;
    }
    if (!strncmp(line, "GL1 INK ", 8)) return accept_ink(line, model);
    if (!strncmp(line, "GL1 CAPS ", 9)) return accept_caps(line, model);
    if (!strncmp(line, "GL1 ART ", 8)) return accept_art(line, model, false);
    if (!strncmp(line, "GL1 ARTJ ", 9)) return accept_art(line, model, true);
    unsigned number, cpu, memory, hour, minute, second;
    if (!strncmp(line, "GL1 DESK ", 9)) return accept_desktop(line + 9, model);
    if (!strncmp(line, "GL1 BAT ", 8)) {
        unsigned mouse, keyboard;
        if (!model->connected || sscanf(line, "GL1 BAT %8[0-9a-f] %9u %3u %3u%c",
            tag, &number, &mouse, &keyboard, &extra) != 4 || strcmp(tag, session) ||
            number != sequence || number <= battery_sequence ||
            mouse > BATTERY_UNKNOWN || keyboard > BATTERY_UNKNOWN) return false;
        char canonical[48];
        snprintf(canonical, sizeof canonical, "GL1 BAT %s %u %u %u", session, number, mouse, keyboard);
        if (strcmp(canonical, line)) return false;
        battery_sequence = number;
        battery_us = esp_timer_get_time();
        reply("GL1 BATACK %s %u\n", session, number);
        if (model->mouse_battery == mouse && model->keyboard_battery == keyboard) return false;
        model->mouse_battery = mouse;
        model->keyboard_battery = keyboard;
        status_changed = true;
        return true;
    }
    if (!strncmp(line, "GL1 SYS ", 8)) {
        unsigned volume, mute;
        unsigned long long stamp;
        if (!model->connected || sscanf(line, "GL1 SYS %8[0-9a-f] %9u %3u %1u %10llu%c",
            tag, &number, &volume, &mute, &stamp, &extra) != 5 || strcmp(tag, session) ||
            number != sequence || number <= sys_sequence || volume > 101 || mute > 1 ||
            stamp < 1704067200ULL || stamp >= 4102444800ULL) return false;
        char canonical[80];
        snprintf(canonical, sizeof canonical, "GL1 SYS %s %u %u %u %llu", session, number, volume, mute, stamp);
        if (strcmp(canonical, line)) return false;
        sys_sequence = number;
        sys_us = esp_timer_get_time();
        model->pc_volume_available = volume <= 100;
        if (model->pc_volume_available) {
            model->pc_volume = volume;
            model->pc_muted = mute;
        }
        preferences_pc_clock(model, (time_t)stamp);
        status_changed = true;
        reply("GL1 SYSACK %s %u\n", session, number);
        return true;
    }
    if (!strncmp(line, "GL1 RESULT ", 11) && model->control_pending) {
        char result[16];
        if (sscanf(line, "GL1 RESULT %8[0-9a-f] %9u %15[A-Z_]%c", tag, &number, result, &extra) != 3 ||
            strcmp(tag, session) || number != control_id || !model->connected ||
            esp_timer_get_time() - control_us > 5000000) return false;
        if (strcmp(result, "OK") && strcmp(result, "FAILED") && strcmp(result, "BUSY") &&
            strcmp(result, "NO_PLAYER") && strcmp(result, "UNCONFIRMED") && strcmp(result, "UNSUPPORTED")) return false;
        strcpy(model->control_result, result);
        model->control_pending = false;
        status_changed = true;
        reply("GL1 DONE %s %u %s\n", session, number, result);
        if (queued) {
            queued = false;
            usb_debug_control(model, queued_action, queued_value);
        }
        return true;
    }
    if (!session[0] || sscanf(line, "GL1 M %8[0-9a-f] %9u %3u %3u %2u:%2u:%2u%c",
                              tag, &number, &cpu, &memory, &hour, &minute, &second, &extra) != 7 ||
        strcmp(session, tag) || number <= sequence || number > 999999999 || cpu > 100 ||
        memory > 100 || hour > 23 || minute > 59 || second > 59) return false;
    char canonical[64];
    snprintf(canonical, sizeof(canonical), "GL1 M %s %u %u %u %02u:%02u:%02u",
             tag, number, cpu, memory, hour, minute, second);
    if (strcmp(canonical, line)) return false;

    sequence = number;
    received_us = esp_timer_get_time();
    memmove(model->cpu, model->cpu + 1, DESK_SAMPLES - 1);
    memmove(model->memory, model->memory + 1, DESK_SAMPLES - 1);
    model->cpu[DESK_SAMPLES - 1] = cpu;
    model->memory[DESK_SAMPLES - 1] = memory;
    model->samples++;
    snprintf(model->sampled, sizeof(model->sampled), "%02u:%02u:%02u", hour, minute, second);
    model->usb_metrics = true;
    model->connected = true;
    return true;
}

static bool poll_input(desk_model_t *model, int source)
{
    input_t *input = &inputs[source];
    for (unsigned count = 0; count < MAX_LINE; ++count) {
        if (input->cursor >= input->available) {
            input->available = source ? uart_read_bytes(UART_NUM_0, input->buffer, sizeof input->buffer, 0)
                : usb_serial_jtag_read_bytes(input->buffer, sizeof input->buffer, 0);
            input->cursor = 0;
            if (input->available <= 0) break;
        }
        char byte = input->buffer[input->cursor++];
        if (byte == '\n') {
            input->line[input->length] = 0;
            bool accepted = !input->invalid && accept_line(input->line, model, source);
            input->length = 0;
            input->invalid = false;
            if (accepted) return true;
        } else if (byte < 32 || byte > 126 || input->length == MAX_LINE - 1) {
            input->invalid = true;
        } else {
            input->line[input->length++] = byte;
        }
    }
    return false;
}

bool usb_debug_poll(desk_model_t *model)
{
    static int64_t announced;
    int64_t now = esp_timer_get_time();
    song_changed = status_changed = false;
    if (!model->connected && now - announced > 1000000) {
        const char beacon[] = "GL1 DEVICE GLANCE-P4\n";
        uart_write_bytes(UART_NUM_0, beacon, sizeof beacon - 1);
        announced = now;
    }
    if (model->usb_metrics && model->connected && now - received_us > 5000000) {
        model->samples = model->rate_samples = 0;
        model->connected = false;
        model->desktop = (desk_desktop_t){0};
        model->mouse_battery = model->keyboard_battery = BATTERY_UNKNOWN;
        queued = model->pc_volume_available = false;
        model->control_pending = false;
        model->control_result[0] = 0;
        clear_media(model);
        return true;
    }
    if (model->control_pending && now - control_us > 5000000) {
        queued = false;
        model->control_pending = false;
        strcpy(model->control_result, "TIMEOUT");
        control_us = now;
        status_changed = true;
        return true;
    }
    if ((model->mouse_battery != BATTERY_UNKNOWN || model->keyboard_battery != BATTERY_UNKNOWN) &&
        now - battery_us > 5000000) {
        model->mouse_battery = model->keyboard_battery = BATTERY_UNKNOWN;
        status_changed = true;
        return true;
    }
    if (model->desktop.valid && now - desktop_us > 5000000) {
        model->rate_samples = 0;
        model->desktop = (desk_desktop_t){0};
        status_changed = true;
        return true;
    }
    if (model->pc_volume_available && now - sys_us > 5000000) {
        model->pc_volume_available = false;
        status_changed = true;
        return true;
    }
    if (model->control_result[0] && now - control_us > 7000000) {
        model->control_result[0] = 0;
        status_changed = true;
        return true;
    }
    if ((model->music_mask || model->title[0]) && now - music_us > 5000000) {
        clear_media(model);
        status_changed = true;
        return true;
    }
    return poll_input(model, 0) || poll_input(model, 1);
}

void usb_debug_report(const desk_model_t *model)
{
    if (status_changed) return;
    if (song_changed)
        reply("GL1 MUSIC %s %u %u\n", session, song_sequence, song_check);
    else if (model->connected)
        reply("GL1 ACK %s %u %u %u %s\n", session, sequence, model->cpu[DESK_SAMPLES - 1],
               model->memory[DESK_SAMPLES - 1], model->sampled);
    else
        reply("GL1 STALE %s %u\n", session, sequence);
}
