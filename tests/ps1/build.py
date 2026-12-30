"""Build a standalone Glance prism diagnostic for PCSX HLE, using only Python."""

import argparse
from pathlib import Path
import struct


BLOCK = 2048
SECTORS = 300
ROOT = 20
PROGRAM = b"GLNC_000.01;1"
CONFIG = b"BOOT = cdrom:\\" + PROGRAM + b"\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801FFF00\r\n"


def executable():
    words = [0x3c08bf80]

    def write(register, value):
        words.extend((0x3c090000 | (value >> 16), 0x35290000 | (value & 0xffff),
                      0xad090000 | register))

    for command in (0, 0x08000001, 0x05000000, 0x06c60260, 0x07042018, 0x03000000):
        write(0x1814, command)
    for command in (0xe1000400, 0xe3000000, 0xe403bd3f, 0xe5000000):
        write(0x1810, command)
    redraw = len(words)
    for command in (0x02382717, 0, 0x00f00140):
        write(0x1810, command)
    top, left, center, right, bottom = 0x3000a0, 0x7e004f, 0xa300a0, 0x7e00f1, 0xc000a0
    for triangle in ((0x2093e343, top, left, center), (0x203ea5ff, top, center, right),
                     (0x20f6edef, left, bottom, center), (0x20cf8a52, right, bottom, center)):
        for command in triangle:
            write(0x1810, command)
    words.extend((0x3c0a0002, 0x254affff, 0x1540fffe, 0))
    words.extend((0x10000000 | ((redraw - len(words) - 1) & 0xffff), 0))
    header = bytearray(BLOCK)
    struct.pack_into("<8s8xIIII", header, 0, b"PS-X EXE", 0x80010000, 0, 0x80010000, BLOCK)
    struct.pack_into("<I", header, 0x30, 0x801fff00)
    return header + struct.pack(f"<{len(words)}I", *words).ljust(BLOCK, b"\0")


def both(value, size=4):
    return value.to_bytes(size, "little") + value.to_bytes(size, "big")


def entry(name, extent, length=BLOCK, directory=False):
    size = (34 + len(name)) & ~1
    fields = (bytes((size, 0)) + both(extent) + both(length)
              + bytes((126, 12, 29, 0, 0, 0, 0, 2 if directory else 0, 0, 0))
              + both(1, 2) + bytes((len(name),)) + name)
    return fields.ljust(size, b"\0")


def filesystem():
    root = entry(b"\0", ROOT, directory=True)
    program = executable()
    listing = (root + entry(b"\1", ROOT, directory=True) + entry(PROGRAM, 22, len(program))
               + entry(b"SYSTEM.CNF;1", 21, len(CONFIG)))
    primary = bytearray(BLOCK)
    primary[:7] = b"\1CD001\1"
    primary[8:40] = b"PLAYSTATION".ljust(32)
    primary[40:72] = b"GLANCE_PRISM".ljust(32)
    primary[80:88] = both(SECTORS)
    primary[120:140] = both(1, 2) * 2 + both(BLOCK, 2) + both(10)
    primary[140:144] = struct.pack("<I", 18)
    primary[148:152] = struct.pack(">I", 19)
    primary[156:190] = root
    primary[190:813] = b" " * 623
    primary[813:881] = (b"2026122900000000\0" * 2 + b"0000000000000000\0" * 2)
    primary[881] = 1
    primary[1024:1032] = b"CD-XA001"
    return {16: primary, 17: b"\xffCD001\1", 18: struct.pack("<BBIHBx", 1, 0, ROOT, 1, 0),
            19: struct.pack(">BBIHBx", 1, 0, ROOT, 1, 0), ROOT: listing, 21: CONFIG,
            22: program[:BLOCK], 23: program[BLOCK:]}


def tables():
    forward, inverse, edc = [0] * 256, [0] * 256, []
    for value in range(256):
        forward[value] = (value << 1) ^ (0x11d if value & 128 else 0)
        inverse[value ^ forward[value]] = value
        remainder = value
        for _ in range(8):
            remainder = (remainder >> 1) ^ (0xd8018001 if remainder & 1 else 0)
        edc.append(remainder)
    return forward, inverse, edc


FORWARD, INVERSE, EDC = tables()


def parity(data, rows, columns, stride, increment):
    result = bytearray(rows * 2)
    for row in range(rows):
        index = (row // 2) * stride + (row & 1)
        first = second = 0
        for _ in range(columns):
            value = data[index]
            index = (index + increment) % (rows * columns)
            first = FORWARD[first ^ value]
            second ^= value
        first = INVERSE[FORWARD[first] ^ second]
        result[row], result[rows + row] = first, first ^ second
    return result


def form_one(payload):
    data = bytearray(4) + b"\0\0\x08\0" * 2 + payload.ljust(BLOCK, b"\0")
    checksum = 0
    for value in data[4:]:
        checksum = (checksum >> 8) ^ EDC[(checksum ^ value) & 255]
    data += struct.pack("<I", checksum)
    data += parity(data, 86, 24, 2, 86)
    data += parity(data, 52, 43, 86, 88)
    assert len(data) == 2340
    return data[4:]


def raw_image():
    blocks = filesystem()
    blank = form_one(b"")
    for sector in range(SECTORS):
        seconds, frame = divmod(sector + 150, 75)
        minute, second = divmod(seconds, 60)
        position = bytes(16 * (value // 10) + value % 10 for value in (minute, second, frame))
        yield (b"\0" + b"\xff" * 10 + b"\0" + position + b"\2"
               + (form_one(blocks[sector]) if sector in blocks else blank))


def build(folder):
    folder.mkdir(parents=True, exist_ok=True)
    image = b"".join(raw_image())
    assert len(image) == SECTORS * 2352
    assert image[16 * 2352 + 24:16 * 2352 + 31] == b"\1CD001\1"
    assert image[22 * 2352 + 24:22 * 2352 + 32] == b"PS-X EXE"
    (folder / "prism.bin").write_bytes(image)
    (folder / "prism.cue").write_bytes(
        b'FILE "prism.bin" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n')
    print(f"Created {folder / 'prism.cue'} and prism.bin ({len(image)} bytes)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, nargs="?", default=Path("ps1-check"))
    build(parser.parse_args().output)
