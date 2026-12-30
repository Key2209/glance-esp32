import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DESKTOP = ROOT / "firmware/build-usb-debug"
GAME = ROOT / "game/build-7b/out"
TABLE = "partition_table/partition-table.bin"
GLANCE_FILES = {
    0x2000: "bootloader/bootloader.bin",
    0x8000: TABLE,
    0x10000: "glance.bin",
    0x1000000: "ota_data_initial.bin",
}
GAME_FILES = {0x1010000: "glance_games.bin"}
PS1_FILES = GAME_FILES


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def check_build(folder, files, app, options):
    args = json.loads((folder / "flasher_args.json").read_text())
    offsets = {int(address, 0): name for address, name in args["flash_files"].items()}
    require(offsets == files, f"Unexpected flash layout in {folder}: {offsets}")
    require(args["extra_esptool_args"]["chip"] == "esp32p4", "Expected ESP32-P4")
    require(args["flash_settings"]["flash_size"] == "32MB", "Expected 32 MiB flash")
    config = json.loads((folder / "config/sdkconfig.json").read_text())
    for option in ["BOOTLOADER_APP_ROLLBACK_ENABLE", "ESP32P4_REV_MIN_300",
                   "BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH", "CACHE_L2_CACHE_256KB",
                   "SPIRAM_SPEED_200M", *options]:
        require(config.get(option) is True, f"Missing CONFIG_{option} in {folder}")
    if folder == GAME:
        require(config.get("PCSX_RV32REC_CODE_KB") == 6144,
                "Set CONFIG_PCSX_RV32REC_CODE_KB=6144 to leave room for PS1 save states")
    for address, name in files.items():
        size = (folder / name).stat().st_size
        limit = {0x2000: 0x6000, 0x8000: 0x1000, 0x1000000: 0x2000}.get(address, 0x800000)
        require(0 < size <= limit, f"Invalid image size: {name}")
    image = (folder / f"{app}.bin").read_bytes()
    require(image[0] == 0xE9 and image[80:112].split(b"\0", 1)[0] == app.encode(),
            f"Wrong application image: {app}")
    print(f"{app}  {len(image):,} bytes")


def check():
    check_build(DESKTOP, GLANCE_FILES, "glance", [])
    check_build(GAME, GAME_FILES, "glance_games", [
        "PCSX_WAVESHARE_7B", "PCSX_RV32REC", "PCSX_GPU_THREAD", "PCSX_GPU_THREAD_VOUT",
        "PCSX_GPU_APPROX", "PCSX_P4_VIRTUAL_PAD", "PCSX_LCD_ROTATE_180",
        "PCSX_SD_SINGLE_BLOCK_WRITES",
    ])
    for path in [ROOT / "game/flight/board_run.c", ROOT / "game/gba/gba_run.c",
                 ROOT / "game/quake/quake_run.c"]:
        require(path.is_file(), f"Missing game runner: {path}")
    require((DESKTOP / TABLE).read_bytes() == (GAME / TABLE).read_bytes(),
            "Partition tables differ")
    require((DESKTOP / GLANCE_FILES[0x1000000]).read_bytes() == b"\xff" * 0x2000,
            "Unexpected initial boot selection")
    print("Verified Glance at 0x10000 and combined games at 0x1010000")


if __name__ == "__main__":
    check()
