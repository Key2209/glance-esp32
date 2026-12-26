"""Generate an indexed landscape for the two weather clocks using Pillow."""
import math
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw

WIDTH, HEIGHT, SHORE = 976, 324, 211
randomizer = random.Random(417)
uniform = randomizer.uniform
integer = randomizer.randint


def noise(width, height):
    data = bytes(randomizer.randrange(256) for _ in range(width * height))
    return Image.frombytes("L", (width, height), data).resize((WIDTH, HEIGHT), Image.BICUBIC)


def field():
    layers = [noise(9 * 2**level, 10 * 2**level) for level in range(6)]
    result = Image.new("L", (WIDTH, HEIGHT))
    result.putdata([max(0, min(79, round(sum((value - 128) * weight for value, weight in
                    zip(sample, (.134, .086, .048, .026, .013, .007))) + 37)))
                    for sample in zip(*(layer.getdata() for layer in layers))])
    return result


def profile(points, roughness):
    values = []
    for (start, high), (end, low) in zip(points, points[1:]):
        values.extend(high + (low - high) * offset / (end - start) for offset in range(end - start))
    for scale in [47, 21, 11, 5, 2, 1]:
        wave = noise(WIDTH // scale, 1).crop((0, 0, WIDTH, 1))
        for column, value in enumerate(wave.getdata()):
            values[column] += (value - 128) * roughness * scale ** .65 / 128
    return [round(value) for value in values]


def ridge(canvas, points, roughness, base, mist, timber):
    edge = profile(points, roughness)
    brush = ImageDraw.Draw(canvas)
    for column, top in enumerate(edge):
        for row in range(top, SHORE):
            light = mist * (row - top) / max(1, SHORE - top)
            canvas.putpixel((column, row), base + round(light))
        if timber:
            height = round(timber * uniform(.2, 1))
            brush.line((column, top - height, column, top), base)


def pine(brush, left, ground, height, ink):
    spread = height * uniform(.11, .19)
    top = ground - height
    brush.line((left, top, left, ground), ink, max(1, int(height / 55)))
    for side in (-1, 1):
        for index in range(1, height):
            fraction = index / height
            width = spread * (fraction ** .8) * uniform(.52, 1.14) * side
            depth = top + round(index * .87)
            brush.line((left, depth, left + width, depth + abs(width) * uniform(.24, .68)), ink)
            if height > 26:
                brush.line((left, depth, left + width * .74, depth + abs(width) * .18), ink)


def forest(canvas):
    brush = ImageDraw.Draw(canvas)
    for side, points, color, density in (
        (1, [(0, 142), (135, 152), (300, 190), (398, 195), (493, 221), (569, 230),
             (642, 240), (653, 246), (976, 400)], 95, 17),
        (-1, [(0, 480), (779, 232), (809, 219), (866, 213), (946, 207), (976, 190)], 90, 22),
        (1, [(0, 174), (170, 200), (314, 214), (400, 240), (476, 253), (556, 280),
             (589, 297), (639, 323), (976, 540)], 82, 32),
    ):
        edge = profile(points, .32)
        start = 0 if side == 1 else 779
        end = 653 if color == 95 else 639 if side == 1 else WIDTH
        for column in range(start, end):
            top = edge[column]
            bottom = 246 if color == 95 else 232 if side == -1 else HEIGHT
            brush.line((column, top, column, bottom), color)
            if integer(0, 4) == 0:
                pine(brush, column, top + 4, int(uniform(.4, 1) * density * min(1, (bottom - top) / 14)) + 4, color)
    for column, ground, height in [(835, 216, 40), (852, 217, 61), (861, 221, 42), (932, 217, 78),
                                    (944, 223, 56), (958, 221, 116), (971, 201, 86)]:
        pine(brush, column, ground, height, 84)
    brush.polygon([(862, 204), (878, 185), (914, 185), (926, 204), (925, 218), (862, 218)], 209)
    brush.polygon([(875, 184), (916, 184), (931, 204), (890, 204)], 210)
    brush.polygon([(858, 204), (876, 181), (893, 204), (889, 204), (876, 187), (863, 204)], 82)
    brush.line((877, 182, 916, 182, 930, 201), 211, 2)
    brush.rectangle((907, 174, 911, 188), 84)
    brush.rectangle((906, 173, 912, 175), 82)
    brush.rectangle((864, 205, 888, 218), 208)
    brush.rectangle((874, 195, 878, 199), 212)
    for start in [867, 873, 880, 897, 903, 915]:
        brush.rectangle((start, 207, start + 3, 213), 212)
    brush.line((850, 220, 962, 220), 82, 4)
    for column in range(817, WIDTH):
        brush.line((column, 219 + integer(-2, 2), column, 229 + integer(-1, 1)), 83)
    for column, height in [(829, 25), (841, 50), (851, 37), (858, 17), (928, 23), (940, 56), (967, 88)]:
        pine(brush, column, 228, height, 80)
    for column, height in [(330, 52), (390, 79), (413, 49), (428, 67), (467, 51),
                           (486, 81), (498, 60), (522, 46), (537, 30)]:
        pine(brush, column, 285, height, 80)


def landscape():
    canvas = field()
    ridge(canvas, [(0, 130), (220, 148), (352, 109), (439, 138), (508, 111),
                   (546, 122), (575, 97), (638, 147), (684, 160), (712, 173),
                   (759, 156), (834, 117), (847, 129), (870, 114), (926, 149), (976, 126)], .72, 124, 19, 0)
    ridge(canvas, [(0, 119), (221, 155), (324, 135), (448, 155), (523, 130), (566, 170),
                   (597, 159), (665, 185), (738, 196), (780, 181), (853, 151),
                   (877, 153), (940, 126), (976, 103)], .57, 112, 19, 2)
    ridge(canvas, [(0, 132), (148, 117), (275, 142), (313, 161), (375, 139),
                   (431, 169), (510, 190), (558, 176), (601, 188), (656, 207),
                   (705, 211), (783, 207), (826, 189), (884, 180), (976, 156)], .37, 101, 16, 5)
    pixels = canvas.load()
    for row in range(SHORE, HEIGHT):
        distance = row - SHORE
        wave = math.sin(distance * .52) * distance * .07
        for column in range(0, WIDTH, 4):
            offset = integer(-3, 3) + round(wave)
            sample = SHORE - 1 - int(distance * .96) + round(uniform(-.09, .09) * distance)
            reflection = pixels[min(WIDTH - 1, max(0, column + offset)), min(SHORE - 1, sample)]
            level = 56 if reflection < 80 else (reflection - 80) * .72
            light = round(level - distance * .18 + uniform(-2, 2))
            for step in range(4):
                pixels[column + step, row] = 144 + max(0, min(63, light))
    forest(canvas)
    for row in range(232, HEIGHT):
        depth = row - 232
        offset = integer(-5, 5)
        for column in range(785, WIDTH):
            source = pixels[min(WIDTH - 1, column + offset + integer(-1, 1)), 229 - depth]
            if 80 <= source <= 92 or source >= 208:
                pixels[column, row] = 145 + round(depth / 6) + integer(0, 5)
            if source == 212:
                pixels[column, row] = 213
    brush = ImageDraw.Draw(canvas)
    for _ in range(210):
        column, row = integer(560, 975), integer(214, 323)
        if 144 <= pixels[column, row] <= 207:
            brush.line((column, row, column + integer(2, 21), row), integer(184, 206))
    brush.polygon([(0, 246), (363, 274), (447, 268), (525, 286), (575, 305), (655, 323), (0, 324)], 80)
    brush.polygon([(855, 324), (888, 315), (918, 299), (976, 289), (976, 324)], 80)
    for column in range(907, WIDTH, 3):
        pine(brush, column, 321, integer(13, 37) + (column - 907) // 3, 80)
    return canvas


if __name__ == "__main__":
    data = landscape().tobytes()
    with Path(sys.argv[1]).open("w", encoding="ascii") as output:
        output.write("#include <stdint.h>\nconst uint8_t desk_lake[] = {\n")
        for start in range(0, len(data), 32):
            output.write(",".join(map(str, data[start:start + 32])) + ",\n")
        output.write("};\n")
