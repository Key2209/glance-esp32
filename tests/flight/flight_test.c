#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../game/flight/flight.c"

static uint16_t pixels[HEIGHT][WIDTH + 6];

static bool step(bool touched, int column, int row)
{
    return flight_frame(pixels[0], sizeof pixels[0], 40, touched, column, row);
}

int main(int argc, char **argv)
{
    flight_init();
    assert(!step(false, 0, 0) && game.phase == READY);
    if (argc > 1) {
        FILE *file = fopen(argv[1], "wb");
        assert(file);
        for (int row = 0; row < HEIGHT; ++row)
            assert(fwrite(pixels[row], sizeof(uint16_t), WIDTH, file) == WIDTH);
        assert(fclose(file) == 0);
    }
    assert(!step(true, 256, 271) && game.phase == FLYING);
    for (int frame = 0; frame < 70; ++frame) step(false, 0, 0);
    assert(game.phase == CRASHED);
    for (int frame = 0; frame < 60; ++frame) step(true, 437, 230);
    assert(game.phase == FLYING && game.score == 10);
    for (int row = 0; row < HEIGHT; ++row)
        for (int col = WIDTH; col < WIDTH + 6; ++col) assert(!pixels[row][col]);
    assert(!step(false, 0, 0) && step(true, 42, 19));
    puts("PASS flight, impact, restart, score, exit, pixel stride");
    return 0;
}
