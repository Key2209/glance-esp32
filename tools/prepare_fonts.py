from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


firmware = Path(__file__).resolve().parents[1] / 'firmware'
assets = firmware / 'ui/assets'
fonts = Path('/usr/share/fonts/opentype/noto')


def prepare_font(name, style, size, alphabet):
    font = ImageFont.truetype(str(fonts / f'NotoSansCJK-{style}.ttc'), size, index=2)
    chars = sorted(alphabet)
    offsets = ', '.join(str(ord(char) - ord(chars[0])) for char in chars)
    bitmap, glyphs = [], []
    for char in chars:
        left, top, right, bottom = font.getbbox(char, anchor='ls')
        width, height = right - left, bottom - top
        mask = Image.new('L', (width, height))
        ImageDraw.Draw(mask).text((-left, -top), char, anchor='ls', font=font, fill=255)
        pixels = [value >> 4 for value in mask.getdata()]
        pixels += [0] * (len(pixels) % 2)
        glyphs.append(f'    {{.bitmap_index={len(bitmap)}, .adv_w={round(font.getlength(char) * 16)}, '
                      f'.box_w={width}, .box_h={height}, .ofs_x={left}, .ofs_y={-bottom}}},')
        bitmap.extend(high * 16 + low for high, low in zip(pixels[::2], pixels[1::2]))
    rows = [', '.join(f'0x{value:02x}' for value in bitmap[index:index + 16]) for index in range(0, len(bitmap), 16)]
    source = '#include "lvgl.h"\n\nstatic const uint8_t bitmap[] = {\n    ' + ',\n    '.join(rows) + '\n};\n'
    source += 'static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {\n    {0},\n' + '\n'.join(glyphs) + '\n};\n'
    source += f'''static const uint16_t offsets[] = {{ {offsets} }};
static const lv_font_fmt_txt_cmap_t cmap = {{
    .range_start = {ord(chars[0])}, .range_length = {ord(chars[-1]) - ord(chars[0]) + 1},
    .glyph_id_start = 1, .unicode_list = offsets, .list_length = {len(chars)},
    .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
}};
static const lv_font_fmt_txt_dsc_t format = {{
    .glyph_bitmap = bitmap, .glyph_dsc = glyphs, .cmaps = &cmap,
    .cmap_num = 1, .bpp = 4, .bitmap_format = LV_FONT_FMT_TXT_PLAIN
}};
const lv_font_t desk_font_{name} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {round(size * 1.22)}, .base_line = {round(size * .21)}, .dsc = &format
}};
'''
    (assets / f'desk_{name}_font.c').write_text(source, encoding='utf-8')


characters = {chr(code) for code in range(32, 127)} | {'°'}
for directory in ('app', 'ui/src'):
    for path in (firmware / directory).rglob('*.[ch]'):
        characters.update(char for char in path.read_text(encoding='utf-8') if ord(char) >= 128)
prepare_font('ui', 'Bold', 21, characters)
prepare_font('small', 'Regular', 17, characters)
