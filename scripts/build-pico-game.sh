#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
build="$root/.build/arm-pico-game"
sdk=${PICO_SDK_PATH:-"$root/.build/pico-sdk-2.1.1"}
data="$root/.build/pico-data"
[[ -f "$data/include/date.h" ]] || { echo "Run scripts/build-pico-data.sh first." >&2; exit 1; }
scripts/build-bootstrap.sh sd
mkdir -p "$build/include"
cp -a "$root/.build/arm-pico/include/." "$build/include/"
cp -a "$data/include/." "$build/include/"

# Handle confirmed death at the point where upstream has finished handling
# life-saving and the Wizard "Die?" prompt. Leave the extracted release
# untouched and apply only this hook to a copy for the handheld target.
python3 - "$root" "$build" <<'PY'
import sys
from pathlib import Path

root, build = map(Path, sys.argv[1:])
original = root / ".build/NetHack-NetHack-3.6.7_Released/src/end.c"
sources = (root / ".build/arm-pico/sources.cmake").read_text()
anchor = "    program_state.gameover = 1;\n"
source = original.read_text()
if source.count(anchor) != 1 or sources.count(f'"{original}"') != 1:
    raise SystemExit("Cannot locate the NetHack 3.6.7 confirmed-death hook.")
patched = build / "pico-end.c"
source = source.replace(anchor, anchor + """
    if (how >= DIED && how <= GENOCIDED) {
        extern void pico_remove_dead_save(const char *);
        pico_remove_dead_save(SAVEF);
    }
""")
if not patched.exists() or patched.read_text() != source:
    patched.write_text(source)
(build / "sources.cmake").write_text(sources.replace(f'"{original}"', f'"{patched}"'))
PY

cmake -S pico -B "$build" -G Ninja -DPICO_BOARD=pico -DPICO_SDK_PATH="$sdk" \
    -DPICO_TINYUSB_PATH="$root/.build/tinyusb-86ad6e56c1700e85f1c5678607a762cfe3aa2f47" \
    -DCMAKE_BUILD_TYPE=MinSizeRel -DNH_PICO_GAME=ON \
    -DNH_FATFS_PATH="$root/.build/no-OS-FatFS-SD-SPI-RPi-Pico-196016f525e5b9c161f2b965ddd3045a4ef87649" \
    -DNH_STACK_LINKER_SCRIPT="$root/.build/arm-pico-bootstrap/stack-in-ram.ld" \
    -DNH_SOURCE_LIST="$build/sources.cmake"
cmake --build "$build" --target nethack_probe
if [[ -x "$root/.build/picotool-host/picotool" ]]; then
    picotool="$root/.build/picotool-host/picotool"
else
    picotool=picotool
fi
"$picotool" uf2 convert "$build/nethack_probe.elf" "$build/nethack_probe.uf2" --family rp2040
"$picotool" info "$build/nethack_probe.uf2"
