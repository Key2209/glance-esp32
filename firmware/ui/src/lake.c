#include "components.h"
#include "lake.h"

enum { WIDTH = 976, HEIGHT = 324, SHORE = 211, SKY = 80, WATER = 144, CABIN = 208 };
extern const uint8_t desk_lake[HEIGHT * WIDTH];

enum { TOP, HAZE, GLOW, WOODS, RIDGE, MIST, DEEP, SHALLOWS, CLOUD, SUN, TONES };
typedef struct {
    int minute;
    uint32_t hue[TONES];
} light_t;

static const light_t lights[] = {
    {   0, {0x090f31, 0x354c91, 0x91c0ed, 0x070f24, 0x16274c, 0x5067a3, 0x0e1e43, 0x6686c2, 0x3f5186, 0xfff1cd}},
    { 273, {0x111539, 0x514f93, 0xd591a8, 0x0d1229, 0x252651, 0x766eae, 0x161b42, 0x976eaf, 0x6a6092, 0xffebce}},
    { 325, {0x484e9b, 0xfa9ea3, 0xffd9a2, 0x141a38, 0x504775, 0xe19698, 0x2a2b56, 0xffb7ac, 0xe6a3c1, 0xffebbd}},
    { 360, {0x8272b0, 0xffb070, 0xffd485, 0x182242, 0x704f79, 0xffb090, 0x403a68, 0xffc095, 0xffc3b4, 0xfff5cc}},
    { 414, {0x4d87bd, 0xffdaaf, 0xffe1a0, 0x112d42, 0x536884, 0xe2baa5, 0x254761, 0xffddbb, 0xffdbc6, 0xfff4cf}},
    { 530, {0x286da7, 0xc1e4e7, 0xffefc8, 0x0a3441, 0x356f83, 0xb0d3cf, 0x175968, 0xb8e1de, 0xfff8eb, 0xfff8da}},
    { 740, {0x1e71ad, 0xabe2ef, 0xfff4c8, 0x073644, 0x26708a, 0xb2dedd, 0x065669, 0x9ee2dd, 0xf4fcff, 0xfffce5}},
    { 947, {0x3e7eae, 0xffd99f, 0xffdf9c, 0x152e42, 0x4b6982, 0xeab692, 0x244963, 0xffdaad, 0xffe3ca, 0xfff6d1}},
    {1030, {0x635992, 0xff9856, 0xffb33e, 0x191c37, 0x704464, 0xf98c69, 0x3e315b, 0xffad74, 0xffb096, 0xfff2bc}},
    {1080, {0x433a80, 0xff6f50, 0xffa745, 0x161733, 0x60335c, 0xe77967, 0x30234d, 0xff946e, 0xff8f80, 0xffe6a1}},
    {1115, {0x272659, 0xc36a9d, 0xff976b, 0x0f1329, 0x372856, 0x98619b, 0x1e2043, 0xc276a1, 0x9d6596, 0xffe8c8}},
    {1180, {0x12183e, 0x3e518d, 0x799ed3, 0x080f24, 0x18264e, 0x5567a1, 0x131e43, 0x617fb3, 0x414e81, 0xfff0cc}},
    {1440, {0x090f31, 0x354c91, 0x91c0ed, 0x070f24, 0x16274c, 0x5067a3, 0x0e1e43, 0x6686c2, 0x3f5186, 0xfff1cd}}
};

typedef struct {
    lv_image_dsc_t source;
    lv_obj_t *image;
    int minute, code;
    bool dim;
} lake_t;

static lake_t lakes[2];

static inline uint32_t blend(uint32_t first, uint32_t second, unsigned amount)
{
    uint32_t outer = (first & 0xff00ff) * (256 - amount) + (second & 0xff00ff) * amount;
    uint32_t inner = (first & 0x00ff00) * (256 - amount) + (second & 0x00ff00) * amount;
    return ((outer >> 8) & 0xff00ff) | ((inner >> 8) & 0x00ff00);
}

static inline uint16_t pack(uint32_t rgb, int grain)
{
    int red = (rgb >> 16) + grain;
    int green = ((rgb >> 8) & 255) + grain / 2;
    int blue = (rgb & 255) + grain;
    return ((LV_MIN(255, red) >> 3) << 11) | ((LV_MIN(255, green) >> 2) << 5) | (LV_MIN(255, blue) >> 3);
}

static int solar_time(void)
{
    if (desk.local_minute < 0) return desk.night ? 0 : 720;
    int rise = desk.sunrise_minute, set = desk.sunset_minute;
    if (rise < 0 || set <= rise || set >= 1440) {
        rise = 360;
        set = 1080;
    }
    int elapsed = (desk.local_minute - rise + 1440) % 1440;
    int length = set - rise;
    if (elapsed < length) return 360 + 720 * elapsed / length;
    return (1080 + 720 * (elapsed - length) / (1440 - length)) % 1440;
}

bool lake_snow(void)
{
    int code = desk.weather_code;
    return (code >= 71 && code <= 77) || code == 85 || code == 86;
}

static void palette(uint32_t *tones, uint32_t *inks, int minute, int code)
{
    const light_t *end = lights + 1;
    while (minute > end->minute) ++end;
    const light_t *start = end - 1;
    int factor = (minute - start->minute) * 256 / (end->minute - start->minute);
    bool fog = code == 45 || code == 48;
    int gray = code < 2 ? 0 : code == 2 ? 56 : fog ? 180 : 166;
    int shade = code >= 95 ? 112 : code >= 51 && !lake_snow() ? 68 : code == 3 ? 40 : 0;
    uint32_t veil = blend(start->hue[HAZE], end->hue[HAZE], factor);
    for (int index = 0; index < TONES; ++index) {
        uint32_t tone = blend(start->hue[index], end->hue[index], factor);
        int level = ((tone >> 16) + ((tone >> 8) & 255) * 2 + (tone & 255)) / 4;
        tone = blend(tone, blend(0x0c1730, 0xeaf4fc, level), gray);
        if (fog || lake_snow()) tone = blend(tone, veil, fog ? 105 : 44);
        tones[index] = blend(tone, 0x0b1830, shade + (desk.night ? 46 : 0));
    }
    for (int index = 0; index < 64; ++index) {
        inks[SKY + index] = index < 32 ? blend(tones[WOODS], tones[RIDGE], index * 8) :
                                         blend(tones[RIDGE], tones[MIST], (index - 32) * 8);
        inks[WATER + index] = blend(tones[DEEP], tones[SHALLOWS], index * 4);
    }
    inks[208] = blend(tones[WOODS], 0xca7046, 135);
    inks[209] = blend(tones[WOODS], 0x9f533b, 106);
    inks[210] = lake_snow() ? 0xe3eff7 : blend(tones[WOODS], tones[RIDGE], 154);
    inks[211] = blend(tones[MIST], 0xffcb98, 105);
    inks[212] = 0xffcf71;
    inks[213] = blend(tones[DEEP], 0xffb35d, 158);
}

static void render(uint16_t *output, int width, int height, int minute, int code)
{
    uint32_t tones[TONES], inks[214];
    palette(tones, inks, minute, code);
    bool portrait = width != WIDTH;
    int crop = portrait ? 648 : 0;
    int extra = height - HEIGHT;
    int daylight = 360 - LV_ABS(minute - 720);
    int stars = LV_CLAMP(0, (-daylight - 20) * 4, 256);
    bool moon = daylight < -30;
    int altitude = LV_MIN(360, LV_ABS(daylight));
    int sun_x = moon ? 736 : 664 + LV_CLAMP(0, minute - 360, 720) / 7;
    if (portrait) sun_x += 28;
    int sun_y = extra + 162 - (altitude * (720 - altitude) * 102 / 129600);
    int radius = moon ? 22 : 33 - altitude / 38;
    int visibility = desk.local_minute < 0 ? 0 : LV_CLAMP(0, moon ? (-daylight - 37) * 6 : (daylight + 20) * 11, 256);
    visibility = code >= 3 ? 0 : code == 2 ? visibility * 2 / 3 : visibility;
    int cloud_start = code < 0 ? 50 : code == 0 ? 56 : code == 1 ? 46 : code == 2 ? 32 : 16;
    uint32_t shadow = blend(tones[WOODS], 0x031329, code >= 2 ? 170 : 44);
    uint32_t random = 121;
    for (int row = 0; row < height; ++row) {
        int local = row - extra;
        int sky_row = row * SHORE / (extra + SHORE);
        int depth = local - SHORE;
        uint32_t sky = blend(tones[TOP], tones[HAZE], LV_MIN(256, sky_row * 256 / SHORE));
        int vertical = row - sun_y;
        int ripple = lv_trigo_sin(row * 79 % 360) * (4 + LV_MAX(0, depth) / 9) / 32768;
        int glint = 100 + lv_trigo_sin(row * 137 % 360) * 80 / 32768;
        for (int column = 0; column < width; ++column) {
            int source_x = column + crop;
            int horizontal = source_x - sun_x;
            int material = desk_lake[LV_MAX(0, local) * WIDTH + source_x];
            random = random * 1664525u + 1013904223u;
            uint32_t pixel;
            if (material < SKY) {
                if (portrait) {
                    int cloud_row = row * 90 / (extra + SHORE);
                    material = desk_lake[cloud_row * WIDTH + source_x];
                }
                int distance = horizontal * horizontal + vertical * vertical;
                int halo = 256 * 4800 / (4800 + distance);
                pixel = blend(sky, tones[GLOW], halo * visibility / (moon ? 510 : 256));
                if ((random >> 22) < 4 && code < 3 && sky_row < 150)
                    pixel = blend(pixel, 0xfff8e8, stars * (70 + (int)((random >> 8) & 127)) / 256);
                int edge = radius * radius - distance;
                if (moon) edge = LV_MIN(edge, (horizontal - 10) * (horizontal - 10) +
                                               (vertical + 7) * (vertical + 7) - radius * radius);
                if (edge > -radius) {
                    int opacity = LV_MIN(256, 128 + edge * 128 / radius);
                    pixel = blend(pixel, tones[SUN], opacity * visibility / 256);
                }
                int coverage = LV_CLAMP(0, (material - cloud_start) * 9, code > 2 ? 150 : 205);
                if (coverage) pixel = blend(pixel, tones[CLOUD], coverage);
            } else {
                pixel = inks[material];
                if (material >= WATER && material < CABIN) {
                    int offset = LV_ABS(horizontal + ripple);
                    if (offset < 108) {
                        int reflection = (108 - offset) / 2 + LV_MAX(0, 28 - offset) * glint / 28;
                        pixel = blend(pixel, tones[SUN], reflection * visibility / 256);
                    }
                }
            }
            int shade = portrait ? LV_CLAMP(0, (359 - row) * 3 / 4, 128) :
                                   LV_CLAMP(0, (612 - column) * 3 / 4, 120);
            if (shade) pixel = blend(pixel, shadow, shade);
            *output++ = pack(pixel, random >> 29);
        }
    }
}

void lake_create(lv_obj_t *parent, bool portrait)
{
    lake_t *lake = &lakes[portrait];
    int width = portrait ? 304 : WIDTH;
    int height = portrait ? 568 : HEIGHT;
    lv_obj_set_style_bg_color(parent, lv_color_hex(0x243752), 0);
    if (!lake->source.data) {
        lake->source = (lv_image_dsc_t){
            .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,
                       .w = width, .h = height, .stride = width * 2},
            .data_size = width * height * 2, .data = lv_malloc(width * height * 2)
        };
        lake->minute = -1;
    }
    lake->image = lake->source.data ? image(parent, 0, 0, &lake->source) : NULL;
}

void lake_update(bool portrait)
{
    lake_t *lake = &lakes[portrait];
    if (!lake->image) return;
    int minute = solar_time();
    int code = desk.weather == DESK_NO_WEATHER ? -1 : desk.weather_code;
    if (desk.local_minute < 0) minute = desk.night ? -2 : -3;
    if (minute == lake->minute && code == lake->code && desk.night == lake->dim) return;
    lake->minute = minute;
    lake->code = code;
    lake->dim = desk.night;
    render((uint16_t *)lake->source.data, lake->source.header.w, lake->source.header.h, solar_time(), code);
    lv_obj_invalidate(lake->image);
}
