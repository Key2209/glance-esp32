#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include "demo_model.h"
#include "components.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void on_action(desk_action_t action, int value, void *context)
{
    demo_t *demo = context;
    demo_action(demo, action, value);
    desk_ui_update(&demo->model);
}

static bool on_radio(const radio_request_t *request, void *context)
{
    demo_t *demo = context;
    demo_radio(demo, request);
    desk_ui_update(&demo->model);
    return true;
}

static int save_screenshot(lv_display_t *display, const char *path)
{
    lv_refr_now(display);
    SDL_Renderer *renderer = lv_sdl_window_get_renderer(display);
    SDL_Surface *frame = SDL_CreateRGBSurfaceWithFormat(0, DESK_WIDTH, DESK_HEIGHT, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!frame) return -1;
    int result = SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, frame->pixels, frame->pitch);
    if (result == 0) result = SDL_SaveBMP(frame, path);
    SDL_FreeSurface(frame);
    return result;
}

static lv_indev_data_t touch;

static void read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    LV_UNUSED(input);
    *data = touch;
}

static void press(lv_indev_t *input, int left, int top)
{
    lv_obj_update_layout(lv_screen_active());
    touch.point = (lv_point_t){left, top};
    touch.state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(input);
    touch.state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
    lv_refr_now(NULL);
}

static lv_indev_t *test_pointer(void)
{
    lv_indev_t *input = lv_indev_create();
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_mode(input, LV_INDEV_MODE_EVENT);
    lv_indev_set_read_cb(input, read_touch);
    return input;
}

static void swipe(lv_indev_t *input, int left, int top, int end_x, int end_y)
{
    lv_obj_update_layout(lv_screen_active());
    touch.state = LV_INDEV_STATE_PRESSED;
    for (int step = 0; step <= 6; ++step) {
        touch.point.x = left + (end_x - left) * step / 6;
        touch.point.y = top + (end_y - top) * step / 6;
        lv_indev_read(input);
    }
    touch.state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
    lv_refr_now(NULL);
}

static void settle(void)
{
    uint32_t start = SDL_GetTicks();
    while (SDL_GetTicks() - start < 350U) {
        lv_timer_handler();
        SDL_Delay(5);
    }
}

static int check_computer(lv_indev_t *input, demo_t *demo)
{
    if (pc_view_index() != 0) return 1;
    swipe(input, 270, 250, 760, 250);
    if (pc_view_index() != 0) return 2;
    swipe(input, 760, 250, 270, 250);
    if (pc_view_index() != 1 || desk_ui_modal()) return 3;
    swipe(input, 560, 250, 551, 252);
    if (pc_view_index() != 1) return 4;
    swipe(input, 600, 170, 482, 390);
    if (pc_view_index() != 1) return 5;
    swipe(input, 500, 330, 500, 160);
    if (pc_view_index() != 1 || desk_ui_modal()) return 6;
    swipe(input, 760, 250, 270, 265);
    if (pc_view_index() != 2) return 7;
    swipe(input, 760, 250, 270, 250);
    if (pc_view_index() != 2) return 8;
    swipe(input, 270, 250, 760, 250);
    if (pc_view_index() != 1) return 9;
    press(input, 885, 462);
    if (!desk_ui_modal()) return 10;
    swipe(input, 620, 295, 452, 295);
    if (!desk_ui_modal() || pc_view_index() != 1 || abs(demo->model.desktop.browser - 25) > 4) return 11;
    desk_ui_back();
    swipe(input, 510, 10, 510, 154);
    if (!desk_ui_modal() || pc_view_index() != 1) return 12;
    desk_ui_back();
    swipe(input, 270, 96, 760, 96);
    if (pc_view_index() != 0 || desk_ui_modal()) return 13;
    swipe(input, 760, 96, 270, 96);
    if (pc_view_index() != 1) return 14;
    swipe(input, 760, 381, 270, 381);
    if (pc_view_index() != 2) return 15;
    demo->model.motion = true;
    desk_ui_update(&demo->model);
    swipe(input, 270, 250, 760, 250);
    settle();
    if (pc_view_index() != 1) return 16;
    swipe(input, 270, 250, 760, 250);
    settle();
    if (pc_view_index() != 0 || desk_ui_modal()) return 17;
    desk_model_t *model = &demo->model;
    model->motion = false;
    desk_ui_update(model);
    for (int card = 0; card < 3; ++card) {
        if (card) swipe(input, 760, 250, 270, 250);
        if (pc_view_index() != card) return 18;
        for (int point = 0; point < 3; ++point) {
            press(input, 411 + point * 101, 96);
            if (pc_view_index() != card || desk_ui_modal()) return 28;
            press(input, 490 + point * 22, 392);
            if (pc_view_index() != card || desk_ui_modal()) return 29;
        }
        press(input, 473, 462);
        if (!desk_ui_modal()) return 19;
        int target = model->desktop.output == 1 ? 0 : 1;
        press(input, 480, 134 + target * 55);
        if (!desk_ui_modal() || model->desktop.output != target) return 20;
        int previous = model->desktop.browser;
        swipe(input, 548, 295, previous < 50 ? 645 : 452, 295);
        if (!desk_ui_modal() || model->desktop.browser == previous) return 21;
        desk_ui_back();
        if (desk_ui_modal() || pc_view_index() != card) return 22;
        press(input, 145, 555);
        press(input, 395, 555);
        if (pc_view_index() != card || desk_ui_modal()) return 23;
        on_action(DESK_TOGGLE_LINK, 0, demo);
        if (model->connected) return 24;
        press(input, 473, 462);
        if (desk_ui_modal() || model->desktop.output != target) return 25;
        on_action(DESK_TOGGLE_LINK, 0, demo);
        if (!model->connected || model->samples != 1 || model->rate_samples != 1) return 26;
        if (pc_view_index() != card) return 27;
    }
    return 0;
}

static int check_dropdown(lv_indev_t *input, demo_t *demo)
{
    desk_model_t *model = &demo->model;
    bool playing = model->playing;
    int speaker = model->volume;
    swipe(input, 920, 12, 920, 155);
    if (!desk_ui_modal()) return 43;
    press(input, 410, 111);
    if (!model->radios[RADIO_WIFI].connected || !desk_ui_modal()) return 44;
    press(input, 183, 80);
    press(input, 550, 111);
    if (model->radios[RADIO_BLE].enabled || !model->radios[RADIO_WIFI].connected) return 45;
    press(input, 550, 111);
    press(input, 640, 111);
    if (!model->radios[RADIO_BLE].enabled || !desk_ui_modal()) return 46;
    desk_ui_back();
    swipe(input, 640, 190, 510, 190);
    if (!desk_ui_modal() || abs(model->brightness - 58) > 5) return 47;
    swipe(input, 580, 254, 435, 254);
    if (!desk_ui_modal() || abs(model->pc_volume - 25) > 5 || model->volume != speaker) return 48;
    swipe(input, 440, 254, 485, 153);
    if (!desk_ui_modal() || abs(model->brightness - 58) > 5) return 49;
    swipe(input, 512, 337, 512, 175);
    if (desk_ui_modal()) return 50;
    press(input, 750, 34);
    if (!desk_ui_modal()) return 51;
    press(input, 318, 111);
    if (model->radios[RADIO_WIFI].enabled || !model->radios[RADIO_BLE].enabled || !desk_ui_modal()) return 52;
    press(input, 318, 111);
    if (!model->radios[RADIO_WIFI].enabled || !desk_ui_modal()) return 53;
    press(input, 862, 457);
    if (desk_ui_modal() || model->playing != playing) return 54;
    press(input, 862, 457);
    if (model->playing == playing) return 55;

    press(input, 880, 555);
    press(input, 150, 273);
    bool night = model->night;
    swipe(input, 510, 10, 510, 154);
    if (!desk_ui_modal()) return 56;
    press(input, 797, 186);
    if (desk_ui_modal() || model->night != night) return 57;
    press(input, 399, 186);
    if (model->night == night) return 58;
    swipe(input, 510, 10, 510, 154);
    press(input, 664, 316);
    if (!desk_ui_modal()) return 59;
    press(input, 485, 308);
    if (model->night != night) return 60;
    press(input, 960, 52);
    if (desk_ui_modal()) return 61;
    return 0;
}

static int check_desktop(lv_indev_t *input, demo_t *demo)
{
    desk_model_t *model = &demo->model;
    desk_desktop_t *desktop = &model->desktop;
    desk_ui_show(DESK_COMPUTER);
    press(input, 885, 457);
    if (!desk_ui_modal()) return 62;
    int volume = model->pc_volume, backlight = model->brightness;
    swipe(input, 525, 233, 452, 233);
    swipe(input, 620, 295, 548, 295);
    swipe(input, 465, 357, 645, 357);
    if (abs(desktop->music - 25) > 4 || abs(desktop->browser - 50) > 4 ||
        abs(desktop->game - 75) > 4 || model->pc_volume != volume) return 63;
    swipe(input, 611, 419, 452, 419);
    if (abs(desktop->brightness - 25) > 4 || model->brightness != backlight) return 64;
    press(input, 600, 145);
    press(input, 480, 189);
    if (desktop->output != 1 || !desk_ui_modal()) return 65;
    press(input, 600, 145);
    desk_ui_back();
    if (!desk_ui_modal() || desktop->output != 1) return 66;
    press(input, 460, 509);
    if (demo->last_scene != 0) return 67;
    desktop->scenes = 1;
    desktop->browser = 101;
    desk_ui_update(model);
    press(input, 710, 509);
    swipe(input, 560, 295, 645, 295);
    if (demo->last_scene != 0 || desktop->browser != 101) return 68;
    desktop->scenes = 3;
    desktop->valid = false;
    desk_ui_update(model);
    press(input, 710, 509);
    swipe(input, 452, 233, 684, 233);
    if (demo->last_scene != 0 || abs(desktop->music - 25) > 4) return 69;
    desktop->valid = true;
    desk_ui_update(model);
    press(input, 710, 509);
    if (demo->last_scene != 1) return 70;
    desk_ui_back();
    if (desk_ui_modal()) return 71;
    desk_ui_quick();
    swipe(input, 610, 429, 800, 429);
    if (abs(desktop->brightness - 75) > 4 || model->brightness != backlight) return 72;
    press(input, 790, 52);
    desk_ui_back();
    if (!desk_ui_modal()) return 73;
    desk_ui_back();
    return desk_ui_modal() ? 74 : 0;
}

static unsigned game_launches;
static desk_game_mode_t last_game;

static desk_game_result_t test_launch(desk_game_mode_t mode, void *context)
{
    if (!context) return DESK_GAME_FAILED;
    last_game = mode;
    ++game_launches;
    return DESK_GAME_STARTING;
}

static int check_game(lv_indev_t *input)
{
    static const struct {
        int x;
        int y;
        desk_game_mode_t mode;
    } modes[] = {
        {372, 204, DESK_GAME_PS1},
        {652, 204, DESK_GAME_FLIGHT},
        {372, 284, DESK_GAME_GBA},
        {652, 284, DESK_GAME_QUAKE},
    };
    desk_ui_quick();
    press(input, 640, 52);
    if (!desk_ui_modal() || panel_is_quick()) return 75;
    desk_ui_set_game_launcher(test_launch);
    for (size_t index = 0; index < sizeof modes / sizeof modes[0]; ++index) {
        press(input, modes[index].x, modes[index].y);
        press(input, 615, 461);
        if (game_launches != index + 1 || last_game != modes[index].mode || !desk_ui_modal())
            return (int)(76 + index);
        desk_ui_game_result(DESK_GAME_FAILED);
    }
    press(input, 340, 461);
    if (!panel_is_quick()) return 81;
    desk_ui_back();
    desk_ui_set_game_launcher(NULL);
    return desk_ui_modal() ? 82 : 0;
}

static int check_control_center(lv_indev_t *input, demo_t *demo)
{
    desk_model_t *model = &demo->model;
    press(input, 920, 34);
    if (!desk_ui_modal()) return 1;
    press(input, 500, 130);
    if (!desk_ui_modal() || !model->radios[RADIO_WIFI].connected) return 2;
    press(input, 183, 80);
    if (!desk_ui_modal()) return 3;
    press(input, 382, 214);
    if (model->radios[RADIO_BLE].enabled || !model->radios[RADIO_WIFI].connected) return 4;
    press(input, 382, 214);
    press(input, 500, 214);
    if (!model->radios[RADIO_BLE].enabled || !desk_ui_modal()) return 5;
    desk_ui_back();
    if (!desk_ui_modal()) return 6;

    press(input, 485, 308);
    if (!model->night) return 7;
    press(input, 485, 308);
    press(input, 825, 308);
    if (model->night || !model->motion) return 8;
    press(input, 825, 308);
    if (model->motion) return 9;
    swipe(input, 886, 377, 702, 377);
    if (abs(model->brightness - 58) > 4) return 10;
    swipe(input, 630, 481, 798, 481);
    if (abs(model->pc_volume - 75) > 4 || model->volume != 58) return 11;
    swipe(input, 733, 533, 606, 533);
    if (abs(model->volume - 25) > 4 || !desk_ui_modal()) return 12;

    press(input, 826, 216);
    if (model->playing || !desk_ui_modal()) return 13;
    press(input, 920, 216);
    if (demo->track != 1) return 14;
    press(input, 732, 216);
    if (demo->track != 0) return 15;
    swipe(input, 512, 586, 512, 450);
    if (desk_ui_modal()) return 16;
    press(input, 862, 457);
    if (!model->playing) return 17;
    press(input, 920, 34);
    if (!desk_ui_modal()) return 18;
    press(input, 100, 280);
    if (desk_ui_modal()) return 19;

    desk_ui_quick();
    press(input, 900, 52);
    if (desk_ui_modal()) return 20;
    press(input, 520, 186);
    if (!desk_ui_modal() || !model->radios[RADIO_WIFI].enabled) return 21;
    desk_ui_back();
    if (desk_ui_modal()) return 22;
    press(input, 150, 273);
    swipe(input, 700, 273, 830, 273);
    if (model->brightness < 80) return 23;
    desk_ui_quick();
    press(input, 820, 133);
    if (desk_ui_modal()) return 24;
    press(input, 723, 538);
    if (model->playing) return 25;
    desk_ui_quick();
    press(input, 960, 52);
    if (desk_ui_modal()) return 26;
    press(input, 723, 538);
    if (!model->playing) return 27;

    swipe(input, 880, 14, 881, 123);
    if (!desk_ui_modal()) return 28;
    press(input, 410, 111);
    press(input, 413, 516);
    press(input, 183, 80);
    press(input, 789, 142);
    if (!desk_ui_modal() || !model->wifi_saved || model->radios[RADIO_WIFI].connected) return 29;
    press(input, 430, 285);
    desk_ui_back();
    press(input, 430, 213);
    if (!model->radios[RADIO_WIFI].connected) return 30;
    press(input, 183, 80);
    press(input, 640, 111);
    press(input, 844, 80);
    if (desk_ui_modal()) return 31;

    desk_ui_quick();
    bool playing = model->playing;
    int original_volume = model->pc_volume;
    model->connected = false;
    model->pc_volume_available = false;
    desk_ui_update(model);
    press(input, 826, 216);
    swipe(input, 600, 481, 885, 481);
    if (!desk_ui_modal() || model->playing != playing || model->pc_volume != original_volume ||
        model->connected) return 32;
    model->connected = model->pc_volume_available = true;
    desk_ui_update(model);
    press(input, 378, 481);
    if (!model->pc_muted || model->muted) return 33;
    press(input, 378, 481);
    press(input, 378, 533);
    if (!model->muted || model->pc_muted) return 34;
    press(input, 378, 533);
    swipe(input, 695, 533, 742, 431);
    if (!desk_ui_modal() || model->pc_volume != original_volume) return 35;
    desk_ui_back();
    desk_ui_back();
    press(input, 790, 233);
    if (!desk_ui_modal()) return 36;
    press(input, 410, 422);
    if (!desk_ui_modal()) return 37;
    press(input, 261, 105);
    if (!desk_ui_modal()) return 38;
    desk_ui_back();
    if (desk_ui_modal()) return 39;
    for (int iteration = 0; iteration < 12; ++iteration) {
        swipe(input, 921, 14, 921, iteration % 2 ? 66 : 173);
        if (!desk_ui_modal()) return 40;
        press(input, iteration % 2 ? 410 : 640, 111);
        desk_ui_back();
        if (!desk_ui_modal()) return 41;
        desk_ui_back();
        if (desk_ui_modal()) return 42;
    }
    int result = check_dropdown(input, demo);
    if (!result) result = check_desktop(input, demo);
    return result ? result : check_game(input);
}

typedef struct { int red, green, blue; } sky_sample_t;

static bool sample_region(lv_display_t *display, SDL_Rect area, sky_sample_t *sample)
{
    static uint32_t pixels[224 * 150];
    int count = area.w * area.h;
    if (count <= 0 || (size_t)count > sizeof pixels / sizeof *pixels) return false;
    lv_refr_now(display);
    if (SDL_RenderReadPixels(lv_sdl_window_get_renderer(display), &area, SDL_PIXELFORMAT_ARGB8888,
                             pixels, area.w * sizeof(*pixels))) return false;
    int red = 0, green = 0, blue = 0;
    for (int index = 0; index < count; ++index) {
        red += (pixels[index] >> 16) & 255;
        green += (pixels[index] >> 8) & 255;
        blue += pixels[index] & 255;
    }
    *sample = (sky_sample_t){red / count, green / count, blue / count};
    return true;
}

static int color_distance(sky_sample_t first, sky_sample_t second)
{
    return abs(first.red - second.red) + abs(first.green - second.green) + abs(first.blue - second.blue);
}

static int check_clock(lv_display_t *display, lv_indev_t *input, demo_t *demo)
{
    static const struct { const char *time, *weather; int code; } scenes[] = {
        {"06:00", "clear", 0}, {"12:00", "clear", 0}, {"18:00", "clear", 0},
        {"00:00", "clear", 0}, {"12:00", "cloudy", 2}, {"12:00", "rain", 61}
    };
    enum { SCENE_COUNT = sizeof(scenes) / sizeof(scenes[0]) };
    sky_sample_t home[SCENE_COUNT], center[SCENE_COUNT];
    desk_model_t *model = &demo->model;
    if (demo_set_time(demo, "24:00") || demo_set_time(demo, "12:60") || demo_set_time(demo, "1:03")) return 1;
    for (unsigned index = 0; index < SCENE_COUNT; ++index) {
        if (!demo_set_time(demo, scenes[index].time) || !demo_set_weather(demo, scenes[index].weather)) return 2;
        on_action(DESK_REFRESH_WEATHER, 0, demo);
        if (strcmp(model->clock, scenes[index].time) || model->weather_code != scenes[index].code) return 3;
        if (!sample_region(display, (SDL_Rect){630, 96, 224, 150}, &home[index])) return 4;
        desk_ui_quick();
        if (!desk_ui_modal() || !sample_region(display, (SDL_Rect){56, 31, 224, 25}, &center[index])) return 5;
        desk_ui_back();
        if (desk_ui_modal()) return 6;
        printf("%s %s: home #%02x%02x%02x, center #%02x%02x%02x\n", model->clock, scenes[index].weather,
               home[index].red, home[index].green, home[index].blue,
               center[index].red, center[index].green, center[index].blue);
    }
    for (unsigned index = 0; index < SCENE_COUNT; ++index) {
        if (index == 1) continue;
        if (color_distance(home[1], home[index]) < 8) return 7;
        if (color_distance(center[1], center[index]) != 0) return 8;
    }
    if (home[1].green < home[3].green + 24 || color_distance(home[0], home[2]) < 8) return 9;
    on_action(DESK_TOGGLE_FORMAT, 0, demo);
    demo_step(demo, 1000);
    if (model->local_minute != 12 * 60 || strcmp(model->period, "PM")) return 10;
    press(input, 790, 233);
    if (!desk_ui_modal()) return 11;
    desk_ui_back();
    return desk_ui_modal() ? 12 : 0;
}

static int check_music(demo_t *demo)
{
    lv_indev_t *input = test_pointer();
    press(input, 723, 538);
    if (demo->model.playing) return 1;
    press(input, 876, 48);
    press(input, 951, 48);
    press(input, 512, 538);
    if (demo->model.playing) return 2;
    press(input, 512, 538);
    if (!demo->model.playing) return 3;
    press(input, 624, 538);
    if (demo->track != 1) return 4;
    press(input, 400, 538);
    if (demo->track != 0) return 5;
    press(input, 512, 445);
    if (abs((int)demo->model.position_s - demo->model.duration_s / 2) > 1) return 6;
    touch.point = (lv_point_t){512, 461};
    touch.state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(input);
    touch.point.x = 719;
    lv_indev_read(input);
    demo_step(demo, 1000);
    desk_ui_update(&demo->model);
    touch.state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
    if (abs((int)demo->model.position_s - demo->model.duration_s * 3 / 4) > 2) return 7;
    demo->model.control_pending = true;
    desk_ui_update(&demo->model);
    press(input, 305, 461);
    if (abs((int)demo->model.position_s - demo->model.duration_s / 4) > 2) return 8;
    demo->model.control_pending = false;
    desk_ui_update(&demo->model);
    desk_ui_quick();
    if (!desk_ui_modal()) return 9;
    desk_ui_back();
    press(input, 56, 48);
    press(input, 723, 538);
    if (demo->model.playing || desk_ui_modal()) return 10;
    press(input, 680, 295);
    demo->model.lyric[0] = 0;
    demo->model.sync.count = 0;
    demo->model.sync.next[0] = 0;
    desk_ui_update(&demo->model);
    press(input, 500, 305);
    press(input, 512, 538);
    if (!demo->model.playing) return 11;
    press(input, 56, 48);
    press(input, 56, 48);
    press(input, 723, 538);
    if (!demo->model.playing) return 12;
    return 0;
}

static uint32_t ink_time, invalid_pixels;

static uint32_t ink_clock(void)
{
    return ink_time;
}

static void count_invalid_pixels(lv_event_t *event)
{
    const lv_area_t *area = lv_event_get_param(event);
    invalid_pixels += lv_area_get_width(area) * lv_area_get_height(area);
}

enum { INK_WIDTH = 320, INK_HEIGHT = 112 };
typedef uint32_t ink_frame_t[INK_HEIGHT][INK_WIDTH];

static int ink_frame(lv_display_t *display, unsigned elapsed, ink_frame_t frame)
{
    ink_time += elapsed;
    lv_timer_handler();
    lv_refr_now(display);
    const SDL_Rect area = {(DESK_WIDTH - INK_WIDTH) / 2, (DESK_HEIGHT - INK_HEIGHT) / 2, INK_WIDTH, INK_HEIGHT};
    return SDL_RenderReadPixels(lv_sdl_window_get_renderer(display), &area, SDL_PIXELFORMAT_ARGB8888,
                                frame, sizeof(frame[0]));
}

static int check_text_sweep(lv_display_t *display, desk_model_t *model, bool focus)
{
    static ink_frame_t prior, current;
    model->lyric_ink = (desk_ink_t){0};
    model->playing = true;
    model->motion = false;
    strcpy(model->lyric, "海岸");
    desk_music_sync_t *sync = &model->sync;
    sync->position_ms = sync->start_ms = focus ? 14000 : 10000;
    sync->end_ms = sync->start_ms + 2400;
    sync->count = focus ? 0 : 2;
    sync->offsets[0] = 0;
    sync->offsets[1] = 1200;
    ++sync->sequence;
    desk_ui_update(model);
    desk_ui_music_mode(focus, false);
    if (ink_frame(display, 100, prior)) return 20;
    unsigned updates = 0;
    int last_column = -1;
    for (unsigned step = 0; step < 10; ++step) {
        if (ink_frame(display, 100, current)) return 21;
        int right = -1;
        for (int row = 20; row < INK_HEIGHT - 20; ++row)
            for (int column = 0; column < INK_WIDTH; ++column)
                if (prior[row][column] != current[row][column]) right = LV_MAX(right, column);
        if (right >= 0) {
            if (right < last_column || right > (focus ? 170 : 172)) return 22;
            if (right > last_column) ++updates;
            last_column = right;
        }
        memcpy(prior, current, sizeof(current));
    }
    printf("%s sweep: %u distinct advances inside first glyph\n", focus ? "Full text" : "Player", updates);
    if (updates < 6) return 23;
    model->playing = false;
    desk_ui_update(model);
    if (ink_frame(display, 300, current) || memcmp(prior, current, sizeof(current))) return 24;
    return 0;
}

static int check_lyric_clock(desk_model_t *model)
{
    model->playing = true;
    desk_music_sync_t *sync = &model->sync;
    sync->start_ms = 20000;
    sync->position_ms = 21000;
    sync->end_ms = 36000;
    ++sync->sequence;
    desk_ui_update(model);
    if (lyric_position() != 21000) return 25;

    const int errors[] = {-240, 180, -24, 24};
    for (unsigned sample = 0; sample < sizeof(errors) / sizeof(errors[0]); ++sample) {
        uint32_t prior = lyric_position();
        sync->position_ms = (int32_t)prior + errors[sample];
        ++sync->sequence;
        desk_ui_update(model);
        if (lyric_position() != prior) return 26;
        for (int step = 0; step < 10; ++step) {
            ink_time += 100;
            uint32_t now = lyric_position();
            uint32_t advance = now - prior;
            if (advance < 88 || advance > 112) return 27;
            if (sample == 0 && advance >= 100) return 28;
            if (sample == 1 && advance <= 100) return 29;
            if (sample >= 2 && advance != 100) return 30;
            prior = now;
        }
    }

    const uint32_t paused = lyric_position();
    model->playing = false;
    desk_ui_update(model);
    ink_time += 60;
    if (lyric_position() != paused) return 31;
    sync->position_ms = paused - 80;
    ++sync->sequence;
    desk_ui_update(model);
    ink_time += 800;
    if (lyric_position() != sync->position_ms) return 32;
    model->playing = true;
    desk_ui_update(model);
    ink_time += 40;
    if (lyric_position() != sync->position_ms + 40) return 33;
    sync->position_ms += 120;
    ++sync->sequence;
    desk_ui_update(model);
    if (lyric_position() != sync->position_ms) return 34;

    sync->position_ms -= 2000;
    ++sync->sequence;
    desk_ui_update(model);
    if (lyric_position() != sync->position_ms) return 35;
    sync->position_ms += 90;
    sync->start_ms = sync->position_ms;
    ++sync->sequence;
    desk_ui_update(model);
    if (lyric_position() != sync->start_ms) return 36;
    return 0;
}

static int check_ink(lv_display_t *display, desk_model_t *model)
{
    static uint8_t mask[INK_HEIGHT][INK_WIDTH];
    static ink_frame_t reference, frame;
    for (int row = 0; row < INK_HEIGHT; ++row)
        if (row % (INK_HEIGHT / 2) >= 6 && row % (INK_HEIGHT / 2) < INK_HEIGHT / 2 - 6)
            memset(mask[row] + 8, 255, INK_WIDTH - 16);
    ink_time = lv_tick_get();
    lv_tick_set_cb(ink_clock);
    model->playing = model->motion = true;
    strcpy(model->lyric, "ABCD");
    model->lyric_ink = (desk_ink_t){mask[0], INK_WIDTH, INK_HEIGHT, 2};
    desk_music_sync_t *sync = &model->sync;
    sync->start_ms = sync->position_ms = 1000;
    sync->end_ms = 0;
    sync->count = 0;
    ++sync->sequence;
    desk_ui_update(model);
    desk_ui_music_mode(true, false);
    if (ink_frame(display, 400, reference)) return 1;
    desk_ui_music_pulse(255);
    if (ink_frame(display, 80, frame) || memcmp(frame, reference, sizeof(frame))) return 2;

    model->playing = false;
    sync->end_ms = 2600;
    sync->count = 4;
    for (unsigned letter = 0; letter < sync->count; ++letter) sync->offsets[letter] = letter * 400;
    const unsigned steps[] = {1, 2, 3, 4, 1};
    for (unsigned step = 0; step < sizeof(steps) / sizeof(steps[0]); ++step) {
        sync->position_ms = sync->start_ms + steps[step] * 400;
        ++sync->sequence;
        desk_ui_update(model);
        if (ink_frame(display, 40, frame)) return 3;
        for (unsigned letter = 0; letter < sync->count; ++letter) {
            int row = (1 + 2 * (letter / 2)) * INK_HEIGHT / 4;
            int column = (1 + 2 * (letter % 2)) * INK_WIDTH / 4;
            bool lit = frame[row][column] == reference[row][column];
            if (lit != (letter < steps[step])) return 4 + step;
        }
    }
    memcpy(reference, frame, sizeof(frame));
    if (ink_frame(display, 900, frame) || memcmp(frame, reference, sizeof(frame))) return 9;

    model->playing = true;
    ++sync->sequence;
    desk_ui_update(model);
    if (ink_frame(display, 40, reference)) return 10;
    lv_display_add_event_cb(display, count_invalid_pixels, LV_EVENT_INVALIDATE_AREA, NULL);
    if (ink_frame(display, 80, frame) || !memcmp(frame, reference, sizeof(frame))) return 11;
    printf("Ink sweep invalidated %u pixels in a %u pixel mask\n", (unsigned)invalid_pixels, (unsigned)sizeof(mask));
    if (!invalid_pixels || invalid_pixels >= sizeof(mask) / 2) return 12;
    model->playing = false;
    sync->offsets[0] = sync->offsets[1] = 0;
    sync->offsets[2] = sync->offsets[3] = 3200;
    sync->end_ms = sync->start_ms + 6400;
    sync->position_ms = sync->start_ms + 1180;
    ++sync->sequence;
    desk_ui_update(model);
    if (ink_frame(display, 40, reference)) return 13;
    sync->position_ms += 260;
    ++sync->sequence;
    desk_ui_update(model);
    if (ink_frame(display, 40, frame) || !memcmp(frame, reference, sizeof(frame))) return 14;
    if (memcmp(reference[INK_HEIGHT / 2], frame[INK_HEIGHT / 2], sizeof(frame) / 2)) return 15;
    int result = check_text_sweep(display, model, false);
    if (!result) result = check_text_sweep(display, model, true);
    return result ? result : check_lyric_clock(model);
}

static void read_keys(demo_t *demo)
{
    static const struct { SDL_Scancode key; desk_page_t page; } pages[] = {
        { SDL_SCANCODE_1, DESK_HOME }, { SDL_SCANCODE_2, DESK_COMPUTER },
        { SDL_SCANCODE_3, DESK_MUSIC }, { SDL_SCANCODE_4, DESK_SETTINGS }, { SDL_SCANCODE_M, DESK_MUSIC }
    };
    static const struct { SDL_Scancode key; desk_action_t action; } shortcuts[] = {
        { SDL_SCANCODE_SPACE, DESK_PLAY_PAUSE }, { SDL_SCANCODE_LEFT, DESK_PREVIOUS },
        { SDL_SCANCODE_RIGHT, DESK_NEXT }, { SDL_SCANCODE_W, DESK_NEXT_WEATHER },
        { SDL_SCANCODE_N, DESK_TOGGLE_NIGHT }, { SDL_SCANCODE_A, DESK_TOGGLE_MOTION },
        { SDL_SCANCODE_P, DESK_TOGGLE_LINK }
    };
    static uint8_t previous[SDL_NUM_SCANCODES];
    const uint8_t *keys = SDL_GetKeyboardState(NULL);
    if (keys[SDL_SCANCODE_ESCAPE] && !previous[SDL_SCANCODE_ESCAPE]) desk_ui_back();
    if (keys[SDL_SCANCODE_C] && !previous[SDL_SCANCODE_C]) desk_ui_quick();
    if (desk_ui_modal()) {
        memcpy(previous, keys, sizeof(previous));
        return;
    }
    for (unsigned index = 0; index < sizeof(pages) / sizeof(pages[0]); ++index)
        if (keys[pages[index].key] && !previous[pages[index].key]) desk_ui_show(pages[index].page);
    for (unsigned index = 0; index < sizeof(shortcuts) / sizeof(shortcuts[0]); ++index)
        if (keys[shortcuts[index].key] && !previous[shortcuts[index].key]) on_action(shortcuts[index].action, 0, demo);
    const SDL_Scancode radio_keys[] = {SDL_SCANCODE_F, SDL_SCANCODE_B};
    for (int index = 0; index < RADIO_COUNT; ++index) {
        if (keys[radio_keys[index]] && !previous[radio_keys[index]]) {
            radio_request_t request = {.kind = index, .op = demo->model.radios[index].enabled ? RADIO_DISABLE : RADIO_ENABLE};
            on_radio(&request, demo);
        }
    }
    memcpy(previous, keys, sizeof(previous));
}

static bool parse_point(const char *horizontal, const char *vertical, lv_point_t *point)
{
    char *end;
    long left = strtol(horizontal, &end, 10);
    if (end == horizontal || *end || left < 0 || left >= DESK_WIDTH) return false;
    long top = strtol(vertical, &end, 10);
    if (end == vertical || *end || top < 0 || top >= DESK_HEIGHT) return false;
    *point = (lv_point_t){left, top};
    return true;
}

int main(int argc, char **argv)
{
    const char *screenshot = NULL;
    struct { lv_point_t start, end; bool drag; } gestures[16];
    unsigned gesture_count = 0;
    desk_page_t start_page = DESK_HOME;
    bool quick = false, dropdown = false, screen = false, test_center = false, test_clock = false;
    bool test_computer = false;
    bool full = false, lyrics = false, wide = false, test = false, test_ink = false;
    radio_kind_t wireless = RADIO_COUNT;
    demo_t demo;
    demo_defaults(&demo);
    demo.model.screen_sources = SCREEN_SERIAL | SCREEN_VENDOR;
    for (int index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--screenshot") == 0 && index + 1 < argc) {
            screenshot = argv[++index];
        } else if (strcmp(argv[index], "--tap") == 0 || strcmp(argv[index], "--swipe") == 0) {
            bool drag = strcmp(argv[index], "--swipe") == 0;
            int points = drag ? 4 : 2;
            if (gesture_count == sizeof(gestures) / sizeof(gestures[0]) || index + points >= argc) goto usage;
            if (!parse_point(argv[index + 1], argv[index + 2], &gestures[gesture_count].start)) goto usage;
            if (drag && !parse_point(argv[index + 3], argv[index + 4], &gestures[gesture_count].end)) goto usage;
            gestures[gesture_count++].drag = drag;
            index += points;
        } else if (strcmp(argv[index], "--page") == 0 && index + 1 < argc) {
            const char *const names[] = { "home", "computer", "music", "settings" };
            const char *name = argv[++index];
            unsigned page = 0;
            while (page < DESK_PAGE_COUNT && strcmp(name, names[page]) != 0) ++page;
            if (page == DESK_PAGE_COUNT) goto usage;
            start_page = (desk_page_t)page;
        } else if (strcmp(argv[index], "--time") == 0 && index + 1 < argc) {
            if (!demo_set_time(&demo, argv[++index])) goto usage;
        } else if (strcmp(argv[index], "--weather") == 0 && index + 1 < argc) {
            if (!demo_set_weather(&demo, argv[++index])) goto usage;
        } else if (strcmp(argv[index], "--night") == 0) demo.model.night = true;
        else if (strcmp(argv[index], "--static") == 0) demo.model.motion = false;
        else if (strcmp(argv[index], "--offline") == 0) demo.model.host_available = false;
        else if (strcmp(argv[index], "--full") == 0) full = true;
        else if (strcmp(argv[index], "--lyrics") == 0) full = lyrics = true;
        else if (strcmp(argv[index], "--wide") == 0) wide = true;
        else if (strcmp(argv[index], "--paused") == 0) demo.model.playing = false;
        else if (strcmp(argv[index], "--check-music") == 0) test = true;
        else if (strcmp(argv[index], "--check-ink") == 0) test_ink = true;
        else if (strcmp(argv[index], "--check-control-center") == 0) test_center = true;
        else if (strcmp(argv[index], "--check-computer") == 0) test_computer = true;
        else if (strcmp(argv[index], "--check-clock") == 0) test_clock = true;
        else if (strcmp(argv[index], "--quick") == 0) quick = true;
        else if (strcmp(argv[index], "--dropdown") == 0) dropdown = true;
        else if (strcmp(argv[index], "--screen") == 0) screen = true;
        else if (strcmp(argv[index], "--wifi") == 0) wireless = RADIO_WIFI;
        else if (strcmp(argv[index], "--ble") == 0) wireless = RADIO_BLE;
        else if (strcmp(argv[index], "--unpaired") == 0) demo.model.paired = false;
        else goto usage;
    }

    if ((gesture_count || dropdown) && !screenshot) goto usage;
    if (dropdown && (quick || screen || wireless != RADIO_COUNT)) goto usage;
    lv_init();
    lv_display_t *display = lv_sdl_window_create(DESK_WIDTH, DESK_HEIGHT);
    if (!display) {
        fprintf(stderr, "Could not open the SDL2 window: %s\n", SDL_GetError());
        lv_deinit();
        return 1;
    }
    lv_sdl_window_set_title(display, "Glance  /  Simulator  /  1024 x 600");
    lv_sdl_window_set_resizeable(display, false);
    lv_indev_t *mouse = test_center || test_clock || test_computer || gesture_count || dropdown ?
                        test_pointer() : lv_sdl_mouse_create();

    if (test || test_center || test_clock || test_computer) demo.model.motion = false;
    demo_start(&demo);
    desk_ui_init(lv_screen_active(), mouse, on_action, on_radio, &demo);
    if (full || wide || test || test_ink) start_page = DESK_MUSIC;
    if (test_computer) start_page = DESK_COMPUTER;
    desk_ui_show(start_page);
    desk_ui_update(&demo.model);
    if (full || wide) desk_ui_music_mode(lyrics, wide);
    if (dropdown) swipe(mouse, 920, 12, 920, 155);
    else if (quick) desk_ui_quick();
    else if (screen) desk_ui_screen();
    else if (wireless != RADIO_COUNT) desk_ui_wireless(wireless);

    if (test || test_ink || test_center || test_clock || test_computer) {
        int result = test_clock ? check_clock(display, mouse, &demo) :
                     test_computer ? check_computer(mouse, &demo) :
                     test_center ? check_control_center(mouse, &demo) :
                     test_ink ? check_ink(display, &demo.model) : check_music(&demo);
        const char *check = test_clock ? "Clock" : test_computer ? "Computer cards" :
                            test_center ? "Control center" : test_ink ? "Music ink" : "Music touch";
        if (result) fprintf(stderr, "%s check failed at step %d\n", check, result);
        else printf("%s checks passed\n", check);
        lv_deinit();
        return result;
    }
    if (screenshot) {
        for (unsigned index = 0; index < gesture_count; ++index) {
            const lv_point_t start = gestures[index].start;
            if (gestures[index].drag) {
                const lv_point_t end = gestures[index].end;
                swipe(mouse, start.x, start.y, end.x, end.y);
            } else {
                press(mouse, start.x, start.y);
            }
            if (demo.model.motion && index + 1 < gesture_count) settle();
        }
        settle();
        const int result = save_screenshot(display, screenshot);
        if (result != 0) fprintf(stderr, "Could not save screenshot: %s\n", SDL_GetError());
        lv_deinit();
        return result != 0;
    }

    uint32_t last_sample = SDL_GetTicks();
    while (lv_display_get_default() != NULL) {
        const uint32_t tick = SDL_GetTicks();
        if (tick - last_sample >= 1000U) {
            demo_step(&demo, tick - last_sample);
            last_sample = tick;
            desk_ui_update(&demo.model);
        }

        const uint32_t delay = lv_timer_handler();
        if (lv_display_get_default()) read_keys(&demo);
        SDL_Delay(delay > 10U ? 10U : delay ? delay : 1U);
    }
    lv_deinit();
    return 0;

usage:
    fprintf(stderr, "Usage: %s [--page home|computer|music|settings] [--time HH:MM]\n"
                    "          [--weather clear|partly|cloudy|overcast|fog|rain|snow|storm|none]\n"
                    "          [--full] [--lyrics] [--wide] [--paused] [--night] [--static] [--offline] [--unpaired]\n"
                    "          [--quick|--wifi|--ble|--screen] [[--dropdown] [--tap x y|--swipe x1 y1 x2 y2]... --screenshot output.bmp]\n"
                    "          [--check-music|--check-ink|--check-control-center|--check-computer|--check-clock]\n", argv[0]);
    return 2;
}
