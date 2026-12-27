"""Forward only Glance USB debug frames between SSH standard I/O and the P4."""
import os
from pathlib import Path
import re
import select
import sys
import time

import serial


def open_board():
    ports = list(Path("/dev/serial/by-id").glob("usb-Espressif_USB_JTAG_serial_debug_unit_*-if00"))
    if len(ports) != 1:
        raise RuntimeError("Expected one Espressif USB Serial/JTAG device")
    board = serial.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=4, exclusive=True)
    board.dtr = False
    board.rts = False
    board.port = str(ports[0])
    board.open()
    board.reset_input_buffer()
    return board


def write_frame(board, frame):
    for offset in range(0, len(frame), 8192):
        if offset:
            time.sleep(0.065)
        board.write(frame[offset:offset + 8192])


def relay(board):
    inputs = [sys.stdin.fileno(), board.fileno()]
    request = re.compile(rb"GL1 (?:HELLO [a-f0-9]{8}|M [a-f0-9]{8} \d{1,9} \d{1,3} \d{1,3} \d\d:\d\d:\d\d)")
    song = re.compile(rb"GL1 SONG [a-f0-9]{8} \d{1,9} [012] \d{1,5} \d{1,5} [01] \d{1,5} [0-9a-f]*")
    text = re.compile(rb"GL1 TEXT [a-f0-9]{8} \d{1,9} \d{1,5} \d{1,5} [01] \d{1,5} [a-f0-9]{6,1106}")
    sync = re.compile(rb"GL1 SYNC [a-f0-9]{8} [1-9]\d{0,8} (?:\d{1,8} ){3}(?:[a-f0-9]{6} ){2}\d{1,5} (?:[a-f0-9]{2}){2,1154}")
    result = re.compile(rb"GL1 RESULT [a-f0-9]{8} \d{1,9} (?:OK|UNCONFIRMED|FAILED|BUSY|UNSUPPORTED|NO_PLAYER)")
    system = re.compile(rb"GL1 SYS [a-f0-9]{8} \d{1,9} \d{1,3} [01] \d{10}")
    battery = re.compile(rb"GL1 BAT [a-f0-9]{8} [1-9]\d{0,8}(?: (?:0|[1-9]\d?|10[01])){2}")
    battery_ack = re.compile(rb"GL1 BATACK [a-f0-9]{8} [1-9]\d{0,8}")
    desktop = re.compile(rb"GL1 DESK [a-f0-9]{8} [1-9]\d{0,8}(?: (?:-1|0|[1-9]\d{0,11})){2}"
                         rb" (?:-1|\d{1,3}) (?:-1|\d{1,6})(?: (?:0|[1-9]\d?|10[01])){4}"
                         rb" (?:-1|[0-7]) [0-8] [0-3] \d{1,5} (?:-|(?:[a-f0-9]{2}){2,512})")
    desktop_reply = re.compile(rb"GL1 (?:DESKACK [a-f0-9]{8} [1-9]\d{0,8}|KEY [a-f0-9]{8} [1-9]\d{0,8} "
                               rb"(?:(?:BRIGHT|MUSICVOL|WEBVOL|GAMEVOL) (?:0|[1-9]\d?|100)|OUTPUT [0-7]|SCENE [01]))")
    ink = re.compile(rb"GL1 INK [a-f0-9]{8} [1-9]\d{0,8} [TLN] ([1-9]\d{0,2}) ([1-9]\d{0,2}) (0|[1-9]\d{0,2}) (0|[1-9]\d{0,4}) (0|[1-9]\d{0,4}) (?:[a-f0-9]{2}){1,15000}")
    ink_ack = re.compile(rb"GL1 INKACK [a-f0-9]{8} [1-9]\d{0,8} [TLN] (0|[1-9]\d{0,4})")
    ink_query = re.compile(rb"GL1 INKQ [a-f0-9]{8} [1-9]\d{0,8}")
    pulse = re.compile(rb"GL1 PULSE (?:[1-9]\d?|1\d\d|2[0-4]\d|25[0-5])")
    ink_request = re.compile(rb"GL1 INKREQ [a-f0-9]{8} [1-9]\d{0,8} [0-7]")
    caps = re.compile(rb"GL1 CAPS [a-f0-9]{8} [1-9]\d{0,8} (?:[0-9]|1[0-5]) [a-f0-9]{8}")
    art = re.compile(rb"GL1 ART [a-f0-9]{8} [1-9]\d{0,8} (?!00000000 )[a-f0-9]{8} (0|[1-9]\d{0,4}) [a-f0-9]{36864}")
    art_jpeg = re.compile(rb"GL1 ARTJ [a-f0-9]{8} [1-9]\d{0,8} (?!00000000 )[a-f0-9]{8} (0|[1-9]\d{0,4}) (?:[a-f0-9]{2}){1,24000}")
    art_reply = re.compile(rb"GL1 (?:NEEDJ?|ARTACK) [a-f0-9]{8} [1-9]\d{0,8} (?!00000000$)[a-f0-9]{8}")
    reply = re.compile(rb"GL1 (?:READY [a-f0-9]{8}|ACK [a-f0-9]{8} \d{1,9} \d{1,3} \d{1,3} \d\d:\d\d:\d\d|(?:SYSACK|STALE) [a-f0-9]{8} \d{1,9}|MUSIC [a-f0-9]{8} \d{1,9} \d{1,5}|KEY [a-f0-9]{8} \d{1,9} (?:PREV|NEXT|TOGGLE|STOP|VOL \d{1,3}|MUTE [01]|SEEK \d{1,5})|DONE [a-f0-9]{8} \d{1,9} (?:OK|UNCONFIRMED|FAILED|BUSY|UNSUPPORTED|NO_PLAYER))")
    pending = {descriptor: b"" for descriptor in inputs}
    while True:
        readable, _, _ = select.select(inputs, [], [], 15)
        if not readable:
            return
        for descriptor in readable:
            data = os.read(descriptor, 1024)
            if not data:
                return
            lines = (pending[descriptor] + data).split(b"\n")
            pending[descriptor] = lines.pop()
            if len(pending[descriptor]) > 49152:
                return
            for line in lines:
                line = line.rstrip(b"\r")
                if descriptor == inputs[0]:
                    if (request.fullmatch(line) or text.fullmatch(line) or result.fullmatch(line)
                            or system.fullmatch(line) or caps.fullmatch(line) or sync.fullmatch(line)
                            or battery.fullmatch(line) or desktop.fullmatch(line) or ink_query.fullmatch(line) or pulse.fullmatch(line)
                            or ((mask := ink.fullmatch(line)) and int(mask[1]) <= 768 and int(mask[1]) % 4 == 0
                                and int(mask[2]) <= 240 and int(mask[3]) < 384
                                and int(mask[4]) <= 65535 and int(mask[5]) <= 65535)
                            or (len(line) < 49152 and song.fullmatch(line))
                            or ((cover := art.fullmatch(line) or art_jpeg.fullmatch(line)) and int(cover[1]) <= 65535)):
                        write_frame(board, line + b"\n")
                elif (reply.fullmatch(line) or desktop_reply.fullmatch(line) or art_reply.fullmatch(line) or battery_ack.fullmatch(line)
                      or ink_request.fullmatch(line) or ((ack := ink_ack.fullmatch(line)) and int(ack[1]) <= 65535)):
                    sys.stdout.buffer.write(line + b"\n")
                    sys.stdout.buffer.flush()


if __name__ == "__main__":
    with open_board() as device:
        relay(device)
