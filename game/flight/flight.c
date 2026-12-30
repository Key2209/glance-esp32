#include "flight.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 512, HEIGHT = 300, HORIZON = 102, FOCAL = 220 };
enum { READY, FLYING, CRASHED };

typedef struct { int col, row; } point_t;
typedef struct { float side, up, forward; } vertex_t;

static struct {
    uint16_t *pixels;
    size_t stride;
    int phase;
    bool pressed;
    float clock, position, velocity, distance, camera, cooldown;
    unsigned score, best, obstacle;
} game;

static int smaller(int first, int second) { return first < second ? first : second; }
static int larger(int first, int second) { return first > second ? first : second; }

static uint16_t rgb(unsigned color)
{
    return (uint16_t)(((color >> 8) & 0xf800) | ((color >> 5) & 0x07e0) | ((color >> 3) & 31));
}

static unsigned mix(unsigned first, unsigned last, int amount)
{
    const unsigned mask = 0xff00ff;
    unsigned weight = (unsigned)smaller(256, larger(0, amount));
    unsigned outer = ((first & mask) * (256 - weight) + (last & mask) * weight) >> 8;
    unsigned green = ((first & 0xff00) * (256 - weight) + (last & 0xff00) * weight) >> 8;
    return (outer & mask) | (green & 0xff00);
}

static unsigned noise(unsigned seed)
{
    seed = (seed ^ (seed >> 16)) * 0x7feb352du;
    seed = (seed ^ (seed >> 15)) * 0x846ca68bu;
    return seed ^ (seed >> 16);
}

static void span(int row, int left, int right, uint16_t color)
{
    if ((unsigned)row >= HEIGHT) return;
    left = larger(left, 0);
    right = smaller(right, WIDTH);
    uint16_t *line = game.pixels + (size_t)row * game.stride;
    for (int column = left; column < right; ++column) line[column] = color;
}

static void box(int left, int top, int width, int height, unsigned color)
{
    uint16_t tint = rgb(color);
    for (int row = larger(0, top); row < smaller(top + height, HEIGHT); ++row)
        span(row, left, left + width, tint);
}

static void triangle(point_t top, point_t mid, point_t bottom, unsigned color)
{
    if (top.row > mid.row) { point_t temp = top; top = mid; mid = temp; }
    if (mid.row > bottom.row) { point_t temp = bottom; bottom = mid; mid = temp; }
    if (top.row > mid.row) { point_t temp = top; top = mid; mid = temp; }
    if (top.row >= HEIGHT || bottom.row <= 0 || top.row == bottom.row) return;
    uint16_t tint = rgb(color);
    int slope = (bottom.col - top.col) * 1024 / (bottom.row - top.row);
    for (int half = 0; half < 2; ++half) {
        point_t start = half ? mid : top, end = half ? bottom : mid;
        if (start.row == end.row) continue;
        int edge = (end.col - start.col) * 1024 / (end.row - start.row);
        int row = larger(0, start.row);
        int first = top.col * 1024 + (row - top.row) * slope;
        int second = start.col * 1024 + (row - start.row) * edge;
        for (; row < smaller(end.row, HEIGHT); ++row, first += slope, second += edge)
            span(row, smaller(first, second) >> 10, (larger(first, second) >> 10) + 1, tint);
    }
}

static void quad(point_t near_left, point_t near_right, point_t far_right, point_t far_left,
                 unsigned color)
{
    triangle(near_left, near_right, far_right, color);
    triangle(near_left, far_right, far_left, color);
}

static point_t project(float side, float up, float depth)
{
    float scale = FOCAL / depth;
    return (point_t){256 + (int)((side - game.camera) * scale), HORIZON + (int)((4.8f - up) * scale)};
}

static void horizon(void)
{
    for (int row = 0; row < HORIZON; ++row) {
        unsigned sky = row < 57 ? mix(0x5975ab, 0xffaaa0, row * 256 / 57) :
                       mix(0xffaaa0, 0xffe7ae, (row - 57) * 256 / 45);
        span(row, 0, WIDTH, rgb(sky));
        int delta = row - 71;
        if (delta * delta <= 729) {
            int radius = (int)sqrtf(729 - delta * delta);
            span(row, 302 - radius, 303 + radius, rgb(0xfff5c3));
        }
    }
    for (int cloud = 0; cloud < 22; ++cloud) {
        unsigned hash = noise(cloud + 158);
        int left = (int)(hash % 562) - 52, top = 33 + (int)(hash >> 20) % 50;
        int length = 12 + (hash >> 11) % 58;
        triangle((point_t){left, top}, (point_t){left + length, top - 2},
                 (point_t){left + length / 3, top - 4}, 0xffc3ac);
    }
    for (int layer = 0; layer < 3; ++layer) {
        int prev = 0;
        for (int index = 0; index < 21; ++index) {
            unsigned hash = noise(72 * layer + index + 93);
            int height = 6 + (int)(hash % 21) + abs(index - 10) * 2 - layer * 5;
            int left = index * 28 - 17 - 5 * layer;
            unsigned shade = (unsigned[]){0xe8938d, 0xb67e91, 0x82739a}[layer];
            quad((point_t){left, 105}, (point_t){left + 28, 105},
                 (point_t){left + 28, 101 - height}, (point_t){left, 101 - prev}, shade);
            prev = height;
        }
    }
    for (int row = HORIZON; row < HEIGHT; ++row) {
        int offset = row - HORIZON;
        unsigned ocean = offset < 25 ? mix(0xffd3a0, 0x65c9c4, offset * 10) :
                         mix(0x65c9c4, 0x135d81, (offset - 25) * 256 / 174);
        span(row, 0, WIDTH, rgb(ocean));
        unsigned hash = noise((unsigned)(game.clock * 6) + row * 879);
        if ((hash & 7) < 3) {
            int center = 303 + (int)((hash >> 9) % 49) - 24 - offset / 6;
            int length = 2 + (int)((hash >> 16) % 15);
            span(row, center - length, center + length, rgb(mix(0xffedb8, ocean, offset)));
        }
    }
    float travel = fmodf(game.distance, 28.0f);
    for (int index = 0; index < 200; ++index) {
        unsigned hash = noise(index + 14);
        float depth = 4.0f + (float)(hash % 2700) * .01f - travel;
        if (depth < 4.0f) depth += 28.0f;
        point_t ripple = project(((int)(hash >> 17) % 190 - 95) * .1f, 0, depth);
        span(ripple.row, ripple.col, ripple.col + (int)(90 / depth), rgb(0x84ddcf));
    }
}

typedef struct { point_t water, shelf, peak, rim; } ridge_t;

static ridge_t ridge(int side, unsigned index, float depth)
{
    unsigned hash = noise(index + (side == 1 ? 302u : 1000u));
    float coast = 7.2f + (hash % 40) * .055f;
    float high = 5.6f + ((hash >> 8) % 100) * .077f;
    return (ridge_t){project(side * coast, 0, depth),
                     project(side * (coast + .65f), high * .41f, depth),
                     project(side * (coast + 1.95f), high, depth),
                     project(side * (coast + 7.8f), high + .9f, depth)};
}

static void canyon(int side)
{
    unsigned offset = (unsigned)(game.distance / 4.0f);
    float start = 2.0f - fmodf(game.distance, 4.0f);
    ridge_t far = ridge(side, offset + 28, start + 112);
    for (int index = 27; index >= 0; --index) {
        float depth = fmaxf(1.0f, start + index * 4);
        ridge_t near = ridge(side, offset + index, depth);
        unsigned hash = noise(offset + index + (side == 1 ? 33 : 66));
        int fog = smaller(232, (int)(depth * 2.45f));
        unsigned shadow = mix(side < 0 ? 0x263755 : 0x273652, 0xecaaa0, fog);
        unsigned lit = mix(side < 0 ? 0xb15b60 : 0x515476, 0xffbd9d, fog);
        unsigned facet = mix(lit, shadow, 30 + (hash & 127));
        unsigned sand = mix(0xe68263, 0xffcc99, fog);
        quad(near.peak, far.peak, far.rim, near.rim, sand);
        triangle(near.peak, far.peak, near.shelf, (hash & 256) ? facet : lit);
        triangle(far.peak, far.shelf, near.shelf, facet);
        triangle(far.shelf, near.shelf, near.water, shadow);
        triangle(far.water, far.shelf, near.water, mix(shadow, facet, 80));
        quad(near.water, far.water, (point_t){far.water.col, far.water.row + 2},
             (point_t){near.water.col, near.water.row + 5}, 0x93e1d5);
        far = near;
    }
}

static float lane(unsigned index)
{
    static const int lanes[] = {0, -1, 1, 0, 1, -1, 0, -1, 0, 1, 0, -1, 1, 0, 1, -1};
    return 3.9f * lanes[index % 16];
}

static void beacon(float center, float depth)
{
    int fog = smaller(185, (int)depth * 2);
    float height[] = {0, .55f, 3.9f, 4.45f, 5.1f, 5.65f, 5.9f};
    float radius[] = {1.5f, 1.35f, .91f, .86f, .8f, .73f, .51f};
    unsigned bands[] = {0x153853, 0x304961, 0xff543f, 0xfff0ce, 0xff503c, 0xffd66c};
    point_t base = project(center, 0, depth);
    int width = (int)(FOCAL * 1.5f / depth);
    triangle((point_t){base.col - width, base.row}, (point_t){base.col + width, base.row},
             (point_t){base.col - 3 * width, base.row + width / 2}, 0x22677c);
    for (int band = 0; band < 6; ++band) {
        point_t lower = project(center, height[band], depth);
        point_t upper = project(center, height[band + 1], depth);
        int bottom = (int)(radius[band] * FOCAL / depth);
        int top = (int)(radius[band + 1] * FOCAL / depth);
        unsigned tint = mix(bands[band], 0xffd5ab, fog);
        lower.col -= bottom / 3;
        upper.col -= top / 3;
        quad((point_t){base.col - bottom, lower.row}, lower, upper,
             (point_t){base.col - top, upper.row}, mix(tint, 0x181d3d, 97));
        quad(lower, (point_t){base.col + bottom, lower.row},
             (point_t){base.col + top, upper.row}, upper, tint);
    }
    point_t signal = project(center, 6.18f, depth);
    int light = larger(1, width / 7);
    box(signal.col - light, signal.row - light, 2 * light + 1, 2 * light + 1, 0xff492a);
    box(signal.col - light / 2, signal.row - light / 2, light + 1, light + 1, 0xfff8d6);
}

static void aircraft(void)
{
    static const vertex_t vertices[] = {
        {0, .02f, 1.85f}, {.29f, .09f, .52f}, {1.95f, .04f, -.84f},
        {1.98f, .21f, -1.13f}, {.62f, .01f, -.79f}, {.36f, .13f, -1.16f},
        {0, .36f, .17f}, {0, .19f, -1.15f}, {0, -.15f, -1.19f},
        {.59f, .75f, -.98f}, {.88f, .04f, -.86f}, {.33f, .05f, -.15f},
        {1.47f, .07f, -.48f}, {1.49f, .11f, -1.03f}, {.3f, -.14f, -1.17f}
    };
    float roll = -.041f * game.velocity + .04f * sinf(game.clock * 1.62f);
    float bob = .09f * sinf(game.clock * 2.84f);
    float cosine = cosf(roll), sine = sinf(roll);
    point_t shadow = project(game.position, 0, 6.5f);
    triangle((point_t){shadow.col, shadow.row - 20}, (point_t){shadow.col - 57, shadow.row + 12},
             (point_t){shadow.col + 57, shadow.row + 12}, 0x225976);
    for (int sign = -1; sign <= 1; sign += 2) {
        point_t points[15];
        for (int index = 0; index < 15; ++index) {
            vertex_t vertex = vertices[index];
            float side = sign * vertex.side;
            points[index] = project(game.position + side * cosine - vertex.up * sine,
                1.89f + bob + side * sine + vertex.up * cosine, 6.5f + vertex.forward);
        }
        triangle(points[1], points[2], points[4], sign < 0 ? 0xfbf4db : 0xd0e5e7);
        triangle(points[2], points[3], points[4], 0x799cba);
        quad(points[12], points[2], points[3], points[13], 0xff4d34);
        triangle(points[0], points[1], points[6], 0xffeab6);
        triangle(points[1], points[6], points[5], 0x45708e);
        triangle(points[6], points[7], points[5], sign < 0 ? 0x1a344e : 0x2a4b61);
        triangle(points[1], points[5], points[4], 0xf9f3de);
        triangle(points[4], points[9], points[11], 0xff5737);
        triangle(points[9], points[10], points[4], 0xcd3541);
        quad(points[5], points[7], points[8], points[14], 0x152c45);
        int burn = (int)(game.clock * 33) % 4;
        int jet = points[14].col - sign * 6;
        triangle((point_t){jet - 5, points[14].row - 5}, (point_t){jet + 5, points[14].row - 5},
                 (point_t){jet, points[14].row + 9 + burn}, 0xff7342);
        box(jet - 3, points[14].row - 5, 7, 5, 0xfff5a5);
    }
}

static const uint8_t glyphs[][5] = {
    {62,65,65,65,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},
    {39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},{38,73,73,73,62},
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
    {127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
    {127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
    {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},{3,4,120,4,3},
    {97,81,73,69,67}
};

static void label(int center, int top, const char *text, int size, unsigned color)
{
    int left = center - ((int)strlen(text) * 6 - 1) * size / 2;
    for (; *text; ++text, left += size * 6) {
        if (*text == ' ') continue;
        unsigned index = *text >= 'A' ? *text - 'A' + 10 : *text - '0';
        if (index >= sizeof(glyphs) / sizeof(glyphs[0])) continue;
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if (glyphs[index][col] & (1 << row))
                    box(left + col * size, top + row * size, size, size, color);
    }
}

static void dashboard(void)
{
    box(9, 9, 65, 29, 0x122c45);
    label(41, 16, "EXIT", 2, 0xfff4de);
    box(401, 9, 102, 29, 0x122c45);
    char score[12];
    snprintf(score, sizeof score, "%05u", game.score % 100000);
    label(420, 20, "PTS", 1, 0x8ce0d7);
    label(465, 16, score, 2, 0xfff4de);
    if (game.phase != FLYING) {
        const char *title = game.phase == READY ? "SUN RUN" : "IMPACT";
        label(258, 19, title, 3, 0x263456);
        label(256, 16, title, 3, 0xfff7cc);
        box(155, 247, 202, 43, 0x102d45);
        box(155, 247, 202, 2, 0xffb85f);
        label(256, 255, game.phase == READY ? "TAP TO FLY" : "TAP TO RETRY", 2, 0xffe6a2);
        if (game.phase == READY) label(256, 277, "HOLD LEFT OR RIGHT TO STEER", 1, 0xb6e9e0);
        else {
            snprintf(score, sizeof score, "BEST %05u", game.best % 100000);
            label(256, 277, score, 1, 0xb6e9e0);
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        int center = 256 + side * 205;
        unsigned tint = game.velocity * side > 1 ? 0xffcf65 : 0xfff4de;
        for (int step = 0; step < 2; ++step) {
            int tip = center + side * (step * 11);
            for (int row = -9; row <= 9; ++row)
                box(tip - side * abs(row) - 2, 264 + row, 5, 1, tint);
        }
    }
}

void flight_init(void)
{
    memset(&game, 0, sizeof game);
    game.pressed = true;
}

bool flight_frame(uint16_t *pixels, size_t pitch, unsigned elapsed_ms,
                  bool touched, int touch_x, int touch_y)
{
    if (!pixels || pitch < 2 * WIDTH || (pitch & 1)) return false;
    game.pixels = pixels;
    game.stride = pitch / 2;
    float seconds = (elapsed_ms > 100 ? 100 : elapsed_ms) * .001f;
    game.clock += seconds;
    game.cooldown -= seconds;
    bool pressed = touched && !game.pressed;
    game.pressed = touched;
    if (pressed && touch_x >= 0 && touch_x < 84 && touch_y >= 0 && touch_y < 49) return true;
    if (game.phase != FLYING && pressed && game.cooldown <= 0) {
        game.phase = FLYING;
        game.score = game.obstacle = 0;
        game.distance = game.velocity = game.position = 0;
    }
    if (game.phase == FLYING) {
        float target = touched ? (touch_x < 256 ? -8.0f : 8.0f) : 0;
        game.velocity += (target - game.velocity) * fminf(1, seconds * 10);
        game.position = fminf(5.6f, fmaxf(-5.6f, game.position + seconds * game.velocity));
        game.distance += seconds * fminf(24.0f, 12.0f + game.score * .017f);
        float ahead = 21.0f + game.obstacle * 21.0f - game.distance;
        if (fabsf(ahead) < 1.6f && fabsf(game.position - lane(game.obstacle)) < 2.35f) {
            game.phase = CRASHED;
            game.best = game.score > game.best ? game.score : game.best;
            game.cooldown = .45f;
            game.velocity = 0;
        } else if (ahead < -1.6f) {
            ++game.obstacle;
            game.score += 10;
        }
    }
    game.camera = game.position * .38f;
    horizon();
    canyon(-1);
    canyon(1);
    for (int index = 4; index >= 0; --index) {
        unsigned obstacle = game.obstacle + index;
        beacon(lane(obstacle), 27.5f + obstacle * 21.0f - game.distance);
    }
    aircraft();
    dashboard();
    return false;
}
