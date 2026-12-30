"""Build a logo-free, self-contained gpSP diagnostic ROM with GNU Arm binutils."""

import argparse
import itertools
from pathlib import Path
import struct
import subprocess
import tempfile


WIDTH, HEIGHT = 240, 160
VRAM = 0x06000000
KEYS = ("A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L")
LIGHTS = [(26 + 44 * (index % 5), 78 + 34 * (index // 5)) for index in range(10)]
LIGHTS += [(212 - 16 * bit, 43) for bit in range(8)] + [(211, 16)]
GLYPHS = {
    "A": "25755", "B": "65656", "C": "34443", "D": "65556",
    "E": "74647", "F": "74644", "G": "34553", "H": "55755",
    "I": "72227", "K": "55655", "L": "44447", "M": "57755",
    "N": "57775", "O": "25552", "P": "65644", "R": "65655",
    "S": "34216", "T": "72222", "U": "55557", "V": "55552",
    "W": "55775", "X": "55255", "Y": "55222", "/": "11244", " ": "00000",
}


def background():
    pixels = [0x1882] * (WIDTH * HEIGHT)

    def rectangle(left, top, width, height, color):
        assert 0 <= left <= WIDTH - width and 0 <= top <= HEIGHT - height
        for row in range(top, top + height):
            offset = row * WIDTH + left
            pixels[offset:offset + width] = [color] * width

    def label(left, top, text, scale=1, color=0x7fff):
        for index, letter in enumerate(text):
            for row, digit in enumerate(GLYPHS[letter]):
                for column in range(3):
                    if int(digit) & (4 >> column):
                        rectangle(left + (4 * index + column) * scale, top + row * scale,
                                  scale, scale, color)

    label(16, 12, "GLANCE / GBA", 3)
    label(184, 16, "LIVE", 1, 0x67b3)
    rectangle(16, 34, 208, 1, 0x3545)
    label(16, 41, "BOOT", 2, 0x67b3)
    label(56, 44, "SRAM")
    for name, (left, top) in zip(KEYS, LIGHTS):
        label(left + 7 - 2 * len(name), top - 11, name)
    rectangle(16, 132, 208, 1, 0x3545)
    label(16, 142, "PRESS KEYS", 1, 0x67b3)
    label(168, 142, "MENU / EXIT", 1, 0x67b3)
    encoded = bytearray()
    for color, run in itertools.groupby(pixels):
        encoded.extend(struct.pack("<HH", sum(1 for _ in run), color))
    encoded.extend(b"\0\0")
    return encoded


def build():
    source = Path(__file__).resolve().with_name("check.s")
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        addresses = [VRAM + 2 * (top * WIDTH + left) for left, top in LIGHTS]
        (root / "lamps.bin").write_bytes(struct.pack("<19I", *addresses))
        (root / "background.bin").write_bytes(background())
        subprocess.run(["arm-none-eabi-as", "-mcpu=arm7tdmi", "-o", "check.o", str(source)],
                       cwd=root, check=True)
        subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text",
                        "check.o", "check.bin"], cwd=root, check=True)
        rom = bytearray((root / "check.bin").read_bytes())
    assert len(rom) <= 32768
    rom[0xbd] = (-0x19 - sum(rom[0xa0:0xbd])) & 255
    assert rom[:4] == b"\x2e\x00\x00\xea" and not any(rom[4:0xa0])
    assert rom[0xb2] == 0x96 and rom.index(b"SRAM_V110") % 4 == 0
    return bytes(rom).ljust(32768, b"\xff")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, nargs="?", default=Path("glance-check.gba"))
    args = parser.parse_args()
    args.output.write_bytes(build())
    print(f"Created {args.output} (32 KiB)")
