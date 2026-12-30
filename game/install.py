import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
from tempfile import mkdtemp

from check import DESKTOP, GAME, GLANCE_FILES, PS1_FILES, ROOT, TABLE, check, require


def check_backup(data):
    require(len(data) == 32 * 1024 * 1024, "Expected a complete 32 MiB backup")
    current = data[0x8000:0x8C00]
    entries = (DESKTOP / TABLE).read_bytes()[:96]
    legacy = entries + b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(entries).digest()
    require(current == legacy.ljust(len(current), b"\xff"),
            "Expected the original Glance factory-only partition table")
    require(data[0x10000] == 0xE9 and data[0x10050:0x10057] == b"glance\0",
            "Expected an existing Glance desktop")
    for start, size in [(0x1000000, 0x2000), (0x1010000, 0x800000)]:
        require(data.count(b"\xff", start, start + size) == size,
                f"Flash area at {start:#x} is in use, stopping before write")


def install(port):
    check()
    os.umask(0o077)
    backups = ROOT / "backups"
    backups.mkdir(exist_ok=True)
    backup = Path(mkdtemp(prefix="before-games-", dir=backups)) / "flash.bin"
    print(f"Full backup: {backup}", flush=True)
    tool = [sys.executable, "-m", "esptool", "--chip", "esp32p4", "--port", port, "--baud", "921600"]
    subprocess.run([*tool, "read-flash", "0", "ALL", backup], check=True)
    data = backup.read_bytes()
    check_backup(data)
    print(f"Backup SHA-256: {hashlib.sha256(data).hexdigest()}", flush=True)
    write_images(tool)


def write_images(tool):
    images = {offset: DESKTOP / name for offset, name in GLANCE_FILES.items()}
    images.update({offset: GAME / name for offset, name in PS1_FILES.items()})
    pairs = [value for offset, image in sorted(images.items()) for value in (hex(offset), image)]
    subprocess.run([*tool, "write-flash", "--flash-size", "32MB", "--flash-mode", "dio",
                    "--flash-freq", "80m", *pairs], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Install the Glance games image on a factory-only 7B")
    parser.add_argument("--install", required=True, metavar="PORT")
    install(parser.parse_args().install)
