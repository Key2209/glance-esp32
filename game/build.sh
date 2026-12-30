#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
work="$root/game/build-7b"
revision=dd84609b375ce9064125cc8558df673862d76758
gpsp_revision=0015ff0eea6f8d21973beb7776682277e9ecefe5
quake_revision=fe81f2840bc658bc4b009e77b1c6302572446e46
cd "$root/firmware"
if [[ $(idf.py --version) != *"v6.1"* ]]; then
    echo "Use ESP-IDF 6.1.x for the combined game image." >&2
    exit 1
fi
idf.py -B build-usb-debug -DGLANCE_USB_DEBUG=ON build
if ! grep -qx CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y sdkconfig; then
    echo "Enable CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE in the existing Glance sdkconfig." >&2
    exit 1
fi
mkdir -p "$work/src"
cd "$work/src"
if [[ ! -d .git ]]; then
    git init -q
    git remote add origin https://github.com/midworld/pcsx-esp32.git
fi
if ! git rev-parse --verify HEAD >/dev/null 2>&1; then
    git fetch --depth=1 origin "$revision"
    git checkout --detach "$revision"
fi
if [[ $(git rev-parse HEAD) != "$revision" ]]; then
    echo "Unexpected PCSX version in $work/src" >&2
    exit 1
fi
git restore --source="$revision" --worktree -- CMakeLists.txt components/p4_dsi/p4_dsi_touch.c components/p4_dsi/p4_dsi_lcd.c \
    components/p4_shared main tools/tests/menu_test.c tools/tests/console_test.c tools/tests/virtual_pad_console_test.c
gpsp_work="$work/gpsp-src"
if [[ ! -d "$gpsp_work/.git" ]]; then
    git clone --depth=1 https://github.com/midworld/gpsp-esp32.git "$gpsp_work"
fi
cd "$gpsp_work"
if [[ $(git rev-parse HEAD) != "$gpsp_revision" ]]; then
    git fetch --depth=1 origin "$gpsp_revision"
    git checkout --detach "$gpsp_revision"
fi
cd "$work/src"
rm -rf components/gpsp
mkdir -p components
cp -a "$gpsp_work/components/gpsp" components/
cp "$gpsp_work"/main/{gpsp_save.c,gpsp_save_file.c} components/gpsp/
cp "$gpsp_work"/main/include/{gpsp_save.h,gpsp_save_file.h,gpsp_storage.h} components/gpsp/core/include/
cp "$gpsp_work/components/gpsp_platform/gpsp_memory.lf" components/gpsp/
sed -i '/^        "core\/libretro"$/a\
    PRIV_REQUIRES esp_timer\
    LDFRAGMENTS\
        "gpsp_memory.lf"' components/gpsp/CMakeLists.txt
cat >> components/gpsp/CMakeLists.txt <<'EOF'

target_sources(${COMPONENT_LIB} PRIVATE gpsp_save.c gpsp_save_file.c)

# PCSX embeds its own libretro frontend in the same final image. Keep gpSP's
# exported frontend ABI private so the linker cannot bind the GBA runner to
# the PS1 core's retro_* symbols.
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    option_defs_us=gpsp_option_defs_us
    frame_counter=gpsp_frame_counter
    retro_get_system_info=gpsp_retro_get_system_info
    retro_get_system_av_info=gpsp_retro_get_system_av_info
    retro_init=gpsp_retro_init
    retro_deinit=gpsp_retro_deinit
    retro_set_environment=gpsp_retro_set_environment
    retro_set_video_refresh=gpsp_retro_set_video_refresh
    retro_set_audio_sample=gpsp_retro_set_audio_sample
    retro_set_audio_sample_batch=gpsp_retro_set_audio_sample_batch
    retro_set_input_poll=gpsp_retro_set_input_poll
    retro_set_input_state=gpsp_retro_set_input_state
    retro_set_controller_port_device=gpsp_retro_set_controller_port_device
    retro_reset=gpsp_retro_reset
    retro_serialize_size=gpsp_retro_serialize_size
    retro_serialize=gpsp_retro_serialize
    retro_unserialize=gpsp_retro_unserialize
    retro_cheat_reset=gpsp_retro_cheat_reset
    retro_cheat_set=gpsp_retro_cheat_set
    retro_load_game=gpsp_retro_load_game
    retro_load_game_special=gpsp_retro_load_game_special
    retro_unload_game=gpsp_retro_unload_game
    retro_get_region=gpsp_retro_get_region
    retro_get_memory_data=gpsp_retro_get_memory_data
    retro_get_memory_size=gpsp_retro_get_memory_size
    retro_run=gpsp_retro_run
    retro_api_version=gpsp_retro_api_version
)
EOF
quake_work="$work/quake-src"
if [[ ! -d "$quake_work/.git" ]]; then
    git clone --depth=1 https://github.com/espressif/esp32-quake.git "$quake_work"
fi
cd "$quake_work"
if [[ $(git rev-parse HEAD) != "$quake_revision" ]]; then
    git fetch --depth=1 origin "$quake_revision"
    git checkout --detach "$quake_revision"
fi
rm -rf "$work/src/components/quakegeneric"
mkdir -p "$work/src/components"
cp -a components/quakegeneric "$work/src/components/"
cd "$work/src/components/quakegeneric"
sed -i 's/^void Sys_SendKeyEvents (void)/void GlanceUnusedSysSendKeyEvents (void)/' quakegeneric/source/sys_null.c
sed -i '/^#undef true/,/}.*qboolean;/c\#include <stdbool.h>\ntypedef int qboolean;' quakegeneric/source/common.h
sed -i -e 's@/net_bsd.c@/cd_null.c@' -e 's@^#\(.*net_none.c\)@\1@' \
    -e '/net_dgrm.c\|net_udp.c/d' -e '/^idf_build_set_property(COMPILE_OPTIONS/c\target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu17 -w)' CMakeLists.txt
sed -i -e 's@parms.memsize = 20\*1024\*1024;@extern void *glance_quake_arena(int *bytes);@' \
    -e 's@malloc (parms.memsize)@glance_quake_arena(\&parms.memsize)@' quakegeneric/source/quakegeneric.c
cd "$work/src"
git submodule update --init --depth 1 --jobs 2 -- \
    components/pcsx/core/deps/libretro-common components/pcsx/core/deps/libchdr
for patch in "$root"/game/pcsx/*.patch; do
    if ! git apply --reverse --check "$patch" 2>/dev/null; then
        git apply "$patch"
    fi
done
cp "$root/firmware/config/partitions/flash_32mb.csv" partitions_glance.csv
cp "$root/game/pcsx/sdkconfig.defaults" sdkconfig.glance.defaults
defaults="sdkconfig.defaults;sdkconfig.p4.defaults;sdkconfig.waveshare_p4_7b.defaults;sdkconfig.glance.defaults"
idf.py -B ../out -D PCSX_BOARD=waveshare_p4_7b -D "GLANCE_FLIGHT=$root/game/flight" \
    -D "GLANCE_GBA=$root/game/gba" -D "GLANCE_QUAKE=$root/game/quake" \
    -D "SDKCONFIG_DEFAULTS=$defaults" build
python "$root/game/check.py"
