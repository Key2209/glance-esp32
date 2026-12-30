"""Run the Glance adapter with the pinned Quake video driver on the host."""

import os
from pathlib import Path
import subprocess
import tempfile


def main():
    here = Path(__file__).resolve().parent
    game = here.parents[1] / "game"
    components = game / "build-7b" / "src" / "components"
    board = components if (components / "p4_shared").is_dir() else game / "_upstream_pcsx" / "components"
    engine = components if (components / "quakegeneric").is_dir() else game / "_upstream_quake" / "components"
    source = engine / "quakegeneric" / "quakegeneric" / "source"
    if not (source / "vid_null.c").is_file() or not (board / "p4_shared").is_dir():
        raise SystemExit("Prepare the pinned game sources with game/build.sh first.")
    with tempfile.TemporaryDirectory() as temp:
        executable = Path(temp) / ("adapter.exe" if os.name == "nt" else "adapter")
        subprocess.run([
            os.environ.get("CC", "gcc"), "-std=c11", "-O2", "-Wall", "-Werror",
            "-Wno-unused-parameter", f"-I{here}", f"-I{source}",
            f"-I{board / 'p4_shared' / 'include'}", f"-I{board / 'pcsx_platform' / 'include'}",
            str(here / "adapter_test.c"), str(source / "vid_null.c"), "-o", str(executable),
        ], check=True)
        subprocess.run([str(executable)], check=True)
    print("Quake adapter tests passed.")


if __name__ == "__main__":
    main()
