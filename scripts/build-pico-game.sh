#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
build="$root/.build/arm-pico-game"
sdk=${PICO_SDK_PATH:-"$root/.build/pico-sdk-2.1.1"}
data="$root/.build/pico-data"
[[ -f "$data/include/date.h" ]] || { echo "Run scripts/build-pico-data.sh first." >&2; exit 1; }
scripts/build-bootstrap.sh sd --prepare-only
mkdir -p "$build/include"
cp -a "$root/.build/arm-pico/include/." "$build/include/"
cp -a "$data/include/." "$build/include/"

python3 scripts/prepare-game.py "$root" "$build"
python3 scripts/pico-stack.py --uf2-loader \
    "$sdk/src/rp2_common/pico_crt0/rp2040/memmap_default.ld" "$build/memmap-game.ld"

cmake -S pico -B "$build" -G Ninja -DPICO_BOARD=pico -DPICO_SDK_PATH="$sdk" \
    -DPICO_TINYUSB_PATH="$root/.build/tinyusb-86ad6e56c1700e85f1c5678607a762cfe3aa2f47" \
    -DCMAKE_BUILD_TYPE=MinSizeRel -DNH_PICO_GAME=ON \
    -DNH_FATFS_PATH="$root/.build/no-OS-FatFS-SD-SPI-RPi-Pico-196016f525e5b9c161f2b965ddd3045a4ef87649" \
    -DNH_STACK_LINKER_SCRIPT="$build/memmap-game.ld" \
    -DNH_SOURCE_LIST="$build/sources.cmake"
cmake --build "$build" --target nethack_probe
if [[ -x "$root/.build/picotool-host/picotool" ]]; then
    picotool="$root/.build/picotool-host/picotool"
else
    picotool=picotool
fi
"$picotool" uf2 convert "$build/nethack_probe.elf" "$build/nethack_probe.uf2" --family rp2040
python3 scripts/pico_uf2.py "$build/nethack_probe.uf2"
"$picotool" info "$build/nethack_probe.uf2"
