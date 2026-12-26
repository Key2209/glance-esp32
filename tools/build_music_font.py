"""Build the ESP32 music labels' LVGL font from Noto Sans CJK SC."""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def alphabet():
    chars = {chr(code) for code in range(32, 127)}
    chars.update("·—…“”‘’♪♫")
    for lead in range(0xA1, 0xF8):
        for trail in range(0xA1, 0xFF):
            chars.update(bytes((lead, trail)).decode("gb2312", errors="ignore"))
    return sorted(chars)


def build_face(font, chars, stream, name, fallback):
    bitmap = bytearray()
    depth = 4 if font.size == 22 else 2
    glyphs = []
    for char in chars:
        mask, (left, top) = font.getmask2(char, mode="L", anchor="ls")
        width, height = mask.size
        glyphs.append(f"    {{.bitmap_index={len(bitmap)}, .adv_w={round(font.getlength(char) * 16)}, "
                      f".box_w={width}, .box_h={height}, .ofs_x={left}, .ofs_y={-top - height}}},")
        pixels = bytes(mask) + bytes(-len(mask) % 4)
        if depth == 4:
            for index in range(0, len(pixels), 2):
                bitmap.append((pixels[index] & 0xf0) | (pixels[index + 1] >> 4))
        else:
            for index in range(0, len(pixels), 4):
                bitmap.append((pixels[index] & 0xC0) | ((pixels[index + 1] >> 2) & 0x30)
                              | ((pixels[index + 2] >> 4) & 0x0C) | (pixels[index + 3] >> 6))
    if len(bitmap) > 1 << 20:
        raise ValueError("Music font exceeds the LVGL 20-bit bitmap index")
    offsets = ", ".join(str(ord(char) - ord(chars[0])) for char in chars)
    stream.write(f'static const uint8_t {name}_bitmap[] = {{\n')
    for start in range(0, len(bitmap), 24):
        stream.write("    " + ", ".join(map(str, bitmap[start:start + 24])) + ",\n")
    stream.write("};\nstatic const lv_font_fmt_txt_glyph_dsc_t " + name + "_glyphs[] = {\n    {0},\n")
    stream.write("\n".join(glyphs) + "\n};\n")
    stream.write(f"""static const uint16_t {name}_offsets[] = {{ {offsets} }};
static const lv_font_fmt_txt_cmap_t {name}_cmap = {{
    .range_start = {ord(chars[0])}, .range_length = {ord(chars[-1]) - ord(chars[0]) + 1},
    .glyph_id_start = 1, .unicode_list = {name}_offsets, .list_length = {len(chars)},
    .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
}};
static const lv_font_fmt_txt_dsc_t {name}_format = {{
    .glyph_bitmap = {name}_bitmap, .glyph_dsc = {name}_glyphs, .cmaps = &{name}_cmap,
    .cmap_num = 1, .bpp = {depth}, .bitmap_format = LV_FONT_FMT_TXT_PLAIN
}};
const lv_font_t {name} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {font.size + font.size // 4}, .base_line = {font.size // 4}, .dsc = &{name}_format,
    .fallback = {fallback}
}};
""")
    print(f"{name}: {len(chars)} glyphs, {len(bitmap)} bitmap bytes")


def transport_icons(stream):
    for name in ("play", "pause", "previous", "next"):
        scale = 8
        mask = Image.new("L", (48 * scale, 48 * scale))
        draw = ImageDraw.Draw(mask)
        if name == "pause":
            for left in (10, 28):
                draw.rounded_rectangle((left * scale, 6 * scale, (left + 10) * scale, 42 * scale), 3 * scale, fill=255)
        else:
            for left in ((13,) if name == "play" else (7, 23)):
                half = 15 if name == "play" else 9
                radius = 3 if name == "play" else 2
                points = [(left, 24 - half), (left, 24 + half), (left + half * 1.68, 24)]
                draw.polygon([(round(col * scale), round(row * scale)) for col, row in points], fill=255)
                draw.line([(round(col * scale), round(row * scale)) for col, row in points + points[:1]],
                          fill=255, width=radius * scale * 2, joint="curve")
                for col, row in points:
                    draw.ellipse(((col-radius)*scale, (row-radius)*scale, (col+radius)*scale, (row+radius)*scale), fill=255)
            if name == "previous":
                mask = mask.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        mask = mask.resize((48, 48), Image.Resampling.LANCZOS)
        stream.write(f"static const uint8_t {name}_pixels[] = {{\n")
        pixels = mask.tobytes()
        for index in range(0, len(pixels), 48):
            stream.write(",".join(map(str, pixels[index:index+48])) + ",\n")
        stream.write(f""" }};
const lv_image_dsc_t desk_{name} = {{
    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = 48, .h = 48, .stride = 48}},
    .data_size = sizeof {name}_pixels, .data = {name}_pixels
}};
""")


def build_font(source, output, bold):
    chars = alphabet()
    regular = ImageFont.truetype(str(source), 22, index=2, layout_engine=ImageFont.Layout.BASIC)
    with output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write('#include "lvgl.h"\n\n')
        transport_icons(stream)
        build_family(regular, chars, stream, "desk_font_music")
        if bold:
            display = ImageFont.truetype(str(bold), 42, index=2, layout_engine=ImageFont.Layout.BASIC)
            build_family(display, chars, stream, "desk_font_display")


def build_family(font, chars, stream, family):
    fallback = "NULL"
    for start in reversed(range(0, len(chars), 1800)):
        name = family + (str(start) if start else "")
        build_face(font, chars[start:start + 1800], stream, name, fallback)
        fallback = "&" + name


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--bold", type=Path)
    args = parser.parse_args()
    build_font(args.source, args.output, args.bold)
