"""Run the diagnostic ARM code against simulated GBA I/O, VRAM and SRAM."""

import argparse
from pathlib import Path
import struct

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_PC

from build import build, HEIGHT, KEYS, LIGHTS, VRAM, WIDTH


ROM = 0x08000000
IO = 0x04000000
SRAM = 0x0e000000
LIGHT_ON, LIGHT_OFF = 0x4f6b, 0x3545


def boot(rom, save):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    cpu.mem_map(ROM, len(rom))
    cpu.mem_map(SRAM, len(save))
    cpu.mem_map(IO, 0x1000)
    cpu.mem_map(VRAM, 0x18000)
    cpu.mem_write(ROM, rom)
    cpu.mem_write(SRAM, save)
    cpu.mem_write(IO + 0x130, b"\xff\x03")
    cpu.emu_start(ROM, ROM + len(rom), count=200000)
    assert cpu.mem_read(IO, 2) == b"\x03\x04"
    return cpu


def advance(cpu, buttons):
    cpu.mem_write(IO + 0x130, struct.pack("<H", 0x3ff ^ buttons))
    for scanline in (160, 0):
        cpu.mem_write(IO + 6, struct.pack("<H", scanline))
        cpu.emu_start(cpu.reg_read(UC_ARM_REG_PC), ROM + 32768, count=10000)


def lights(cpu):
    seen = 0
    for bit, (left, top) in enumerate(LIGHTS):
        pixel = cpu.mem_read(VRAM + 2 * (top * WIDTH + left), 2)
        color = int.from_bytes(pixel, "little")
        assert color in (LIGHT_ON, LIGHT_OFF)
        if color == LIGHT_ON:
            seen |= 1 << bit
    return seen


def preview(cpu, output):
    from PIL import Image
    image = Image.new("RGB", (WIDTH, HEIGHT))
    framebuffer = cpu.mem_read(VRAM, WIDTH * HEIGHT * 2)
    image.putdata([tuple(((pixel >> shift) & 31) * 255 // 31 for shift in (0, 5, 10))
                   for pixel, in struct.iter_unpack("<H", framebuffer)])
    image.resize((WIDTH * 3, HEIGHT * 3), Image.Resampling.NEAREST).save(output)


def verify(output):
    rom = build()
    assert rom == build()
    assert (sum(rom[0xa0:0xbe]) + 0x19) & 255 == 0
    cpu = boot(rom, b"\xff" * 32768)
    assert lights(cpu) == 1 << 10
    for bit in range(len(KEYS)):
        advance(cpu, 1 << bit)
        assert lights(cpu) == (1 << 10) | (1 << bit)
    for _ in range(23):
        advance(cpu, 0x201)
    assert lights(cpu) == (1 << 18) | (1 << 10) | 0x201
    if output is not None:
        preview(cpu, output)
    advance(cpu, 0)
    assert lights(cpu) & 0x3ff == 0
    save = bytes(cpu.mem_read(SRAM, 32768))
    assert save[:4] == b"\x47\x01\x01\x02"
    cpu = boot(rom, save)
    assert lights(cpu) == 2 << 10
    assert cpu.mem_read(SRAM, 4) == b"\x47\x02\x01\x02"
    print("PASS ARM boot, framebuffer, 10 keys, heartbeat and SRAM reload")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", type=Path)
    verify(parser.parse_args().preview)
