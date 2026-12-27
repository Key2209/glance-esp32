"""Opt-in hardware test. Run with the debug firmware and no other serial clients."""
from io import BytesIO
from pathlib import Path
from struct import pack
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from usb_metrics import open_board, write_frame


def expect(board, expected, timeout=2):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        line = board.readline().strip()
        if line.startswith(b"GL1 "):
            if line != expected:
                raise AssertionError(f"Unexpected response {line!r}, expected {expected!r}")
            print(line.decode())
            return
    raise TimeoutError(expected)


def check_bytes(payload):
    value = 0
    for byte in payload:
        value = (value * 31 + byte) & 65535
    return value


def health(board, **expected):
    board.write(b"GL1 HEALTH\n")
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        line = board.readline().strip()
        if not line.startswith(b"GL1 "):
            continue
        if not line.startswith(b"GL1 HEALTH "):
            raise AssertionError(f"Unexpected response {line!r}")
        fields = dict(field.split("=", 1) for field in line.decode().split()[2:])
        for key, value in expected.items():
            if fields.get(key) != str(value):
                raise AssertionError(f"Expected {key}={value}, got {fields.get(key)}")
        print("HEALTH", " ".join(f"{key}={value}" for key, value in expected.items()))
        return fields
    raise TimeoutError("GL1 HEALTH")


def desktop_tests(board):
    names = "扬声器\0耳机\0".encode()
    header = b"GL1 DESK 1234abcd 1 5000000000 752 58 2300 95 100 0 101 1 2 3 "
    frame = header + f"{check_bytes(names)} {names.hex()}\n".encode()
    for invalid in (frame.replace(b"1234abcd", b"00000000"), frame.replace(b" 1 ", b" 2 ", 1),
                    frame.replace(b" 58 ", b" 151 "), frame.replace(b" 752 ", b" 0752 "),
                    frame.replace(b" 95 ", b" 102 "), frame.replace(b" 2 3 ", b" 1 3 "),
                    frame.replace(b" 2 3 ", b" 2 4 "), frame[:-3] + b"ff\n"):
        board.write(invalid)
    for invalid in (b"a\0b", b"A\0\0", b"a\0\xff\0", b"x" * 64 + b"\0b\0", b"a\0b\0c\0"):
        board.write(header + f"{check_bytes(invalid)} {invalid.hex()}\n".encode())
    board.write(frame)
    expect(board, b"GL1 DESKACK 1234abcd 1")
    board.write(frame)
    health(board, desk=1, down=5000000000, up=752, gpu=58, fan=2300, brightness=95, outputs=2, output=1, scenes=3)


def sync_frame(sequence, payload, times="15234 14000 18000"):
    return (f"GL1 SYNC 1234abcd {sequence} {times} 273b52 a4e6d6 "
            f"{check_bytes(payload)} {payload.hex()}\n").encode()


def ink_frame(sequence, role, text, runs=b"\x07\x47\x87\xc7", size="8 4 0"):
    fields = f"1234abcd {sequence} {role}"
    text_check = check_bytes(text.encode())
    frame = f"GL1 INK {fields} {size} {text_check} {check_bytes(runs)} {runs.hex()}\n"
    return frame.encode(), f"GL1 INKACK {fields} {text_check}".encode()


def ink_query(board, sequence, flags):
    board.write(f"GL1 INKQ 1234abcd {sequence}\n".encode())
    expect(board, f"GL1 INKREQ 1234abcd {sequence} {flags}".encode())


def send_ink(board, *args, **kwargs):
    frame, ack = ink_frame(*args, **kwargs)
    write_frame(board, frame)
    expect(board, ack, 4)


def ink_tests(board, sample, track):
    sample(22)
    track(22)
    board.write(b"GL1 INKQ 00000000 22\nGL1 INKQ 1234abcd 21\nGL1 INKQ 1234abcd 022\n")
    ink_query(board, 22, 3)
    board.write(ink_frame(22, "N", "后句")[0])
    board.write(sync_frame(22, "前句\0后句\0".encode()))
    line = ink_frame(22, "L", "同步测试")[0]
    for invalid in (line.replace(b"1234abcd", b"00000000"), line.replace(b" 22 ", b" 21 "),
                    line.replace(b" L ", b" X "), line.replace(b" 8 ", b" 08 "),
                    line[:-2] + b"\n", line[:-3] + b"zz\n", line[:-3] + b"07\n",
                    ink_frame(22, "L", "错行")[0], ink_frame(22, "T", "文字测试", size="8 4 1")[0],
                    ink_frame(22, "L", "同步测试", b"\xff")[0],
                    ink_frame(22, "L", "同步测试", b"\x00")[0]):
        board.write(invalid)
    for size in ("0 4 0", "8 0 0", "2 16 0", "772 4 0", "8 241 0", "8 4 4", "32 1 1"):
        board.write(ink_frame(22, "L", "同步测试", size=size)[0])
    ink_query(board, 22, 7)
    health(board, ink_title=0, ink_line=0, ink_next=0)
    send_ink(board, 22, "L", "同步测试", size="8 4 2")
    board.write(line)
    ink_query(board, 22, 5)
    send_ink(board, 22, "T", "文字测试", b"\xff" * 2880, "768 240 0")
    send_ink(board, 22, "N", "后句")
    ink_query(board, 22, 0)
    health(board, ink_title=1, ink_line=1, ink_next=1)
    sample(23)
    track(23, "文字测试\0演唱者\0后句\0".encode())
    board.write(ink_frame(22, "N", "后句")[0])
    board.write(ink_frame(23, "L", "同步测试")[0])
    health(board, ink_title=1, ink_line=1, ink_next=0)
    ink_query(board, 23, 0)
    board.write(sync_frame(23, "前句\0下一句\0".encode()))
    ink_query(board, 23, 4)
    send_ink(board, 23, "N", "下一句")
    sample(24)
    track(24)
    health(board, ink_title=1, ink_line=0, ink_next=0)
    ink_query(board, 24, 2)
    sample(25)
    track(25, "新曲\0演唱者\0\0".encode())
    health(board, ink_title=0, ink_line=0, ink_next=0)
    ink_query(board, 25, 1)
    send_ink(board, 25, "T", "新曲")
    ink_query(board, 25, 0)


def cover_tests(board, text_frame, valid):
    pixels = b"\x00\xf8\xe0\x07\x1f\x00" * (96 * 96 // 3)
    check = check_bytes(pixels)
    payload = pixels.hex().encode()
    assert len(payload) == 36864

    def sample(sequence):
        sample_fields = f"1234abcd {sequence} 41 45 13:10:12".encode()
        board.write(b"GL1 M " + sample_fields + b"\n")
        expect(board, b"GL1 ACK " + sample_fields, 4)

    def track(sequence, media=valid):
        frame, checksum = text_frame(media, sequence)
        board.write(frame)
        expect(board, f"GL1 MUSIC 1234abcd {sequence} {checksum}".encode())

    def art(sequence, cover_id="abcd1234", checksum=check):
        return f"GL1 ART 1234abcd {sequence} {cover_id} {checksum} ".encode() + payload + b"\n"

    sample(6)
    track(6)
    board.write(b"GL1 CAPS 00000000 6 15 baad0001\n")
    board.write(b"GL1 CAPS 1234abcd 5 15 baad0002\n")
    board.write(b"GL1 CAPS 1234abcd 7 15 baad0003\n")
    board.write(b"GL1 CAPS 1234abcd 6 16 baad0004\n")
    board.write(b"GL1 CAPS 1234abcd 6 0 00000000\n")
    write_frame(board, art(6))
    sample(7)
    track(7)
    board.write(b"GL1 CAPS 1234abcd 7 15 abcd1234\n")
    expect(board, b"GL1 NEED 1234abcd 7 abcd1234")
    write_frame(board, art(7, checksum=check ^ 1))
    sample(8)
    track(8)
    board.write(b"GL1 CAPS 1234abcd 8 7 abcd1234\n")
    expect(board, b"GL1 NEED 1234abcd 8 abcd1234")
    write_frame(board, art(7))
    sample(9)
    track(9)
    board.write(b"GL1 CAPS 1234abcd 9 7 abcd1234\n")
    expect(board, b"GL1 NEED 1234abcd 9 abcd1234")
    write_frame(board, art(9, "baad0005"))
    sample(10)
    track(10)
    board.write(b"GL1 CAPS 1234abcd 10 15 abcd1234\n")
    expect(board, b"GL1 NEED 1234abcd 10 abcd1234")
    write_frame(board, art(10))
    expect(board, b"GL1 ARTACK 1234abcd 10 abcd1234", 4)
    sample(11)
    track(11)
    board.write(b"GL1 CAPS 1234abcd 11 3 abcd1234\n")
    sample(12)
    board.write(b"GL1 SONG 1234abcd 12 0 0 0 0 0 \n")
    expect(board, b"GL1 MUSIC 1234abcd 12 0")
    board.write(b"GL1 CAPS 1234abcd 12 15 baad0006\n")
    sample(13)
    track(13)
    context = "前句\0后句\0".encode()
    timed = sync_frame(13, context + pack("<4H", 0, 800, 2000, 3200))
    for invalid in [timed.replace(b"1234abcd", b"1234abcf"), timed.replace(b" 13 ", b" 12 "),
                    timed.replace(b" 13 ", b" 14 "), timed.replace(b"15234", b"16234"),
                    timed.replace(b"14000", b"16234"), timed.replace(b"273b52", b"273B52"),
                    timed[:-3] + b"ff\n", timed[:-2] + b"\n", sync_frame(13, b"\0"),
                    sync_frame(13, b"x" * 193 + b"\0\0"), sync_frame(13, b"\0\xc0\x80\0"),
                    sync_frame(13, context + pack("<3H", 0, 1, 2)),
                    sync_frame(13, context + pack("<4H", 0, 2, 1, 3)),
                    sync_frame(13, context + pack("<4H", 0, 1, 2, 4000))]:
        board.write(invalid)
    health(board, sync=0, timed=0, offsets=0)
    board.write(timed)
    board.write(sync_frame(13, b"\0\0", "15234 0 0"))
    health(board, sync=13, timed=1, offsets=4)
    for strength in [b"0", b"0001", b"-1", b"256", b"22x", b"1 ", b"255", b"1"]:
        board.write(b"GL1 PULSE " + strength + b"\n")
    health(board, sync=13, timed=1, offsets=4, pulses=2, playing=1, base="273b52", accent="a4e6d6")
    sample(14)
    track(14)
    health(board, sync=13, timed=1, offsets=4)
    board.write(sync_frame(14, b"\0\0", "15234 0 0"))
    health(board, sync=14, timed=0, offsets=0)
    sample(15)
    track(15, valid.replace("同步测试".encode(), b"x" * 384))
    health(board, sync=0, timed=0, offsets=0)
    board.write(sync_frame(15, (b"y" * 192 + b"\0") * 2 + pack("<384H", *range(384))))
    health(board, sync=15, timed=1, offsets=384)
    sample(16)
    track(16)
    board.write(sync_frame(16, context))
    state = health(board, sync=16, timed=1, offsets=0)
    if state["jpeg"] == "1":
        from PIL import Image

        board.write(b"GL1 CAPS 1234abcd 16 15 aaaa1111\n")
        expect(board, b"GL1 NEEDJ 1234abcd 16 aaaa1111")
        board.write(b"GL1 ARTJ 1234abcd 16 aaaa1111 1 00\n")
        health(board, cover_side=0)
        board.write(b"GL1 ARTJ 1234abcd 16 aaaa1111 0 00\n")
        expect(board, b"GL1 NEED 1234abcd 16 aaaa1111")
        write_frame(board, art(16, "aaaa1111"))
        expect(board, b"GL1 ARTACK 1234abcd 16 aaaa1111", 4)
        health(board, cover_side=96)
        sample(17)
        track(17)
        board.write(sync_frame(17, context))
        board.write(b"GL1 CAPS 1234abcd 17 15 bbbb2222\n")
        expect(board, b"GL1 NEEDJ 1234abcd 17 bbbb2222")
        image = BytesIO()
        Image.new("RGB", (320, 320), (12, 84, 210)).save(image, "JPEG", progressive=False)
        jpeg = image.getvalue()
        write_frame(board, f"GL1 ARTJ 1234abcd 17 bbbb2222 {check_bytes(jpeg)} {jpeg.hex()}\n".encode())
        expect(board, b"GL1 ARTACK 1234abcd 17 bbbb2222", 4)
        health(board, cover=1, cover_side=320)
        sample(18)
        track(18)
        board.write(sync_frame(18, context))
        board.write(b"GL1 CAPS 1234abcd 18 15 bbbb2222\n")
        health(board, cover=1, cover_side=320)
    sample(19)
    track(19)
    send_ink(board, 19, "L", "同步测试")
    health(board, ink_line=1)
    board.write(b"GL1 BAT 1234abcd 19 57 39\n")
    expect(board, b"GL1 BATACK 1234abcd 19")
    health(board, mouse=57, keyboard=39)
    for sequence in (20, 21):
        time.sleep(2.65)
        sample(sequence)
    health(board, usb=1, mouse=101, keyboard=101, ink_line=0)
    board.write(b"GL1 BAT 1234abcd 21 100 0\n")
    expect(board, b"GL1 BATACK 1234abcd 21")
    health(board, mouse=100, keyboard=0)
    ink_tests(board, sample, track)
    board.write(b"GL1 HELLO 1234abce\n")
    expect(board, b"GL1 READY 1234abce")
    health(board, cover_side=0, sync=0, timed=0, offsets=0, mouse=101, keyboard=101,
           ink_title=0, ink_line=0, ink_next=0)


with open_board() as board:
    board.write(b"GL1 HELLO 1234abcd\n")
    expect(board, b"GL1 READY 1234abcd", 5)
    board.write(b"GL1 M 1234abcd 1 101 42 13:10:00\n")
    board.write(b"GL1 M 00000000 1 12 42 13:10:00\n")
    board.write(b"GL1 M 1234abcd 1 12 42 25:10:00\n")
    board.write(b"x" * 80 + b"\nGL1 M 1234abcd 1 0 ")
    time.sleep(0.25)
    board.write(b"100 13:10:01\n")
    expect(board, b"GL1 ACK 1234abcd 1 0 100 13:10:01")
    start = time.monotonic()
    desktop_tests(board)
    for invalid in (b"00000000 1 20 20", b"1234abcd 2 20 20", b"1234abcd 1 102 0",
                    b"1234abcd 1 0 102", b"1234abcd 1 -1 0", b"1234abcd 1 01 2", b"1234abcd 1 0 0x"):
        board.write(b"GL1 BAT " + invalid + b"\n")
    board.write(b"GL1 BAT 1234abcd 1 0 100\n")
    expect(board, b"GL1 BATACK 1234abcd 1")
    board.write(b"GL1 BAT 1234abcd 1 45 88\n")
    health(board, mouse=0, keyboard=100)
    time.sleep(1)
    board.write(b"GL1 M 1234abcd 1 50 50 13:10:02\n")
    expect(board, b"GL1 STALE 1234abcd 1", 5)
    elapsed = time.monotonic() - start
    if not 4.8 <= elapsed < 5.8:
        raise AssertionError(f"Stale interval {elapsed:.2f}s")
    print(f"Stale interval {elapsed:.2f}s")
    health(board, mouse=101, keyboard=101, desk=0)
    board.write(b"GL1 M 1234abcd 2 33 44 13:10:09\n")
    expect(board, b"GL1 ACK 1234abcd 2 33 44 13:10:09")
    board.write(b"GL1 DESK 1234abcd 2 -1 -1 -1 -1 101 101 101 101 -1 0 0 0 -\n")
    expect(board, b"GL1 DESKACK 1234abcd 2")
    health(board, desk=1, gpu=-1, fan=-1, outputs=0, output=-1)
    board.write(b"GL1 BAT 1234abcd 1 13 66\nGL1 BAT 1234abcd 2 101 18\n")
    expect(board, b"GL1 BATACK 1234abcd 2")
    health(board, mouse=101, keyboard=18)
    pixels = 448 * 104 + 336 * 352
    data = bytes([63]) * (pixels // 64)
    check = check_bytes(data)
    frame = f"GL1 SONG 1234abcd 1 2 10 216 1 {check} {data.hex()}\n".encode()
    board.write(b"GL1 SONG 1234abcd 1 2 10 216 1 0 3f\n")
    board.write(frame.replace(b"10 216", b"217 216"))
    board.write(frame.replace(b"3f3f", b"ff3f", 1))
    board.write(frame)
    expect(board, f"GL1 MUSIC 1234abcd 1 {check}".encode())
    board.write(frame)
    board.write(b"GL1 SONG 1234abcd 2 0 0 0 0 0 \n")
    expect(board, b"GL1 MUSIC 1234abcd 2 0")
    board.write(b"GL1 M 1234abcd 3 41 45 13:10:10\n")
    expect(board, b"GL1 ACK 1234abcd 3 41 45 13:10:10")
    board.write(b"GL1 BAT 1234abcd 3 101 101\n")
    expect(board, b"GL1 BATACK 1234abcd 3")
    health(board, mouse=101, keyboard=101)

    def text_frame(payload, number=3):
        checksum = check_bytes(payload)
        return f"GL1 TEXT 1234abcd {number} 15 216 1 {checksum} {payload.hex()}\n".encode(), checksum

    valid = "文字测试\0演唱者\0同步测试\0".encode()
    for invalid in [b"a\0b\0\xc0\x80\0", b"\0b\0c\0", b"x" * 96 + b"\0b\0c\0",
                    b"a\0b\0" + b"x" * 385 + b"\0", valid + b"x", valid[:-1]]:
        board.write(text_frame(invalid)[0])
    board.write(text_frame(valid, 4)[0])
    frame, checksum = text_frame(valid)
    board.write(frame.replace(b"15 216", b"217 216"))
    board.write(frame.replace(valid.hex().encode(), b"61" + valid.hex().encode()[2:]))
    board.write(frame)
    expect(board, f"GL1 MUSIC 1234abcd 3 {checksum}".encode())
    board.write(frame)
    board.write(b"GL1 M 1234abcd 4 41 45 13:10:11\n")
    expect(board, b"GL1 ACK 1234abcd 4 41 45 13:10:11")
    now = int(time.time())
    for invalid in (f"GL1 SYS 00000000 4 88 1 {now}", f"GL1 SYS 1234abcd 4 102 0 {now}",
                    f"GL1 SYS 1234abcd 4 18 2 {now}", f"GL1 SYS 1234abcd 5 20 0 {now}",
                    "GL1 SYS 1234abcd 4 20 0 1"):
        board.write((invalid + "\n").encode())
    system = f"GL1 SYS 1234abcd 4 46 0 {now}\n".encode()
    board.write(system)
    expect(board, b"GL1 SYSACK 1234abcd 4")
    board.write(system)
    board.write(b"GL1 M 1234abcd 5 41 45 13:10:12\n")
    expect(board, b"GL1 ACK 1234abcd 5 41 45 13:10:12")
    board.write(f"GL1 SYS 1234abcd 5 101 0 {now}\n".encode())
    expect(board, b"GL1 SYSACK 1234abcd 5")
    cover_tests(board, text_frame, valid)
