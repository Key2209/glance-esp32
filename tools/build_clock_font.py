"""Build the Glance clock's tabular LVGL font from DejaVu Sans Regular."""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont


CHARS = "-0123456789:"
HEIGHT = 128
BASELINE = 8
SCALE = 4


def glyph(font, char):
    advance = 36 if char == ":" else 88
    tile = Image.new("L", (advance * SCALE, HEIGHT * SCALE))
    draw = ImageDraw.Draw(tile)
    if char == ":":
        for middle in (40, 88):
            draw.ellipse((10 * SCALE, (middle - 8) * SCALE, 26 * SCALE - 1,
                          (middle + 8) * SCALE - 1), fill=255)
    else:
        draw.text((tile.width // 2, (HEIGHT - BASELINE) * SCALE), char,
                  font=font, fill=255, anchor="ms")
        tile = tile.filter(ImageFilter.MinFilter(11))
        ink = tile.crop(tile.getbbox())
        tile = Image.new("L", tile.size)
        tile.paste(ink, ((tile.width - ink.width) // 2, (tile.height - ink.height) // 2))
    tile = tile.resize((advance, HEIGHT), Image.Resampling.LANCZOS).point(lambda value: value / 17)
    bounds = tile.getbbox()
    return advance, bounds[0], HEIGHT - BASELINE - bounds[3], tile.crop(bounds)


def build_font(source, output):
    font = ImageFont.truetype(str(source), 156 * SCALE, layout_engine=ImageFont.Layout.BASIC)
    glyphs = []
    bitmap = bytearray()
    for char in CHARS:
        advance, left, bottom, mask = glyph(font, char)
        glyphs.append(f"    {{.bitmap_index={len(bitmap)}, .adv_w={advance * 16}, "
                      f".box_w={mask.width}, .box_h={mask.height}, .ofs_x={left}, .ofs_y={bottom}}},")
        pixels = mask.tobytes() + b"\0"
        bitmap.extend((high << 4) | low for high, low in zip(pixels[::2], pixels[1::2]))

    offsets = ", ".join(str(ord(char) - ord(CHARS[0])) for char in CHARS)
    with output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write('#include "lvgl.h"\n\nstatic const uint8_t bitmap[] = {\n')
        for start in range(0, len(bitmap), 24):
            stream.write("    " + ", ".join(map(str, bitmap[start:start + 24])) + ",\n")
        stream.write("};\nstatic const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {\n    {0},\n")
        stream.write("\n".join(glyphs) + "\n};\n")
        stream.write(f"""static const uint16_t offsets[] = {{ {offsets} }};
static const lv_font_fmt_txt_cmap_t cmap = {{
    .range_start = {ord(CHARS[0])}, .range_length = {ord(CHARS[-1]) - ord(CHARS[0]) + 1},
    .glyph_id_start = 1, .unicode_list = offsets, .list_length = {len(CHARS)},
    .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
}};
static const lv_font_fmt_txt_dsc_t format = {{
    .glyph_bitmap = bitmap, .glyph_dsc = glyphs, .cmaps = &cmap,
    .cmap_num = 1, .bpp = 4, .bitmap_format = LV_FONT_FMT_TXT_PLAIN
}};
const lv_font_t desk_font_clock = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {HEIGHT}, .base_line = {BASELINE}, .dsc = &format
}};
""")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build_font(args.source, args.output)
