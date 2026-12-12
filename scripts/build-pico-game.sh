#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
board=${1:-${PICO_BOARD:-pico}}
case "$board" in
    pico) chip=rp2040; family=rp2040; loader=--uf2-loader; uf2_options=(); sd_no_dma=OFF ;;
    pico2) chip=rp2350; family=rp2350-arm-s; loader=--uf2-loader-pico2; uf2_options=(--abs-block); sd_no_dma=ON ;;
    *) echo "Use pico or pico2" >&2; exit 2 ;;
esac
build="$root/.build/arm-$board-game"
if [[ -n ${NH_SD_NO_DMA:-} && $NH_SD_NO_DMA != "$sd_no_dma" ]]; then
    build+=-sd-override
fi
sdk=${PICO_SDK_PATH:-"$root/.build/pico-sdk-2.1.1"}
data="$root/.build/pico-data"
[[ -f "$data/include/date.h" ]] || { echo "Run scripts/build-pico-data.sh first." >&2; exit 1; }
scripts/build-bootstrap.sh sd --prepare-only
mkdir -p "$build/include"
cp -a "$root/.build/arm-pico/include/." "$build/include/"
cp -a "$data/include/." "$build/include/"

python3 scripts/prepare-game.py "$root" "$build"
python3 scripts/pico-stack.py "$loader" \
    "$sdk/src/rp2_common/pico_crt0/$chip/memmap_default.ld" "$build/memmap-game.ld"

cmake -S pico -B "$build" -G Ninja -DPICO_BOARD="$board" -DPICO_SDK_PATH="$sdk" \
    -DPICO_TINYUSB_PATH="$root/.build/tinyusb-86ad6e56c1700e85f1c5678607a762cfe3aa2f47" \
    -DPICO_PLATFORM="$family" -DCMAKE_BUILD_TYPE=MinSizeRel -DNH_PICO_GAME=ON \
    -DNH_SD_NO_DMA="${NH_SD_NO_DMA:-$sd_no_dma}" \
    -DNH_FATFS_PATH="$root/.build/no-OS-FatFS-SD-SPI-RPi-Pico-196016f525e5b9c161f2b965ddd3045a4ef87649" \
    -DNH_STACK_LINKER_SCRIPT="$build/memmap-game.ld" \
    -DNH_SOURCE_LIST="$build/sources.cmake"
cmake --build "$build" --target nethack_probe
if [[ -x "$root/.build/picotool-host/picotool" ]]; then
    picotool="$root/.build/picotool-host/picotool"
else
    picotool=picotool
fi
"$picotool" uf2 convert "$build/nethack_probe.elf" "$build/nethack-$board.uf2" \
    --family "$family" "${uf2_options[@]}"
python3 scripts/pico_uf2.py --board "$board" "$build/nethack-$board.uf2"
# Keep the existing Pico 1 image path for scripts and local tooling.
if [[ $board == pico ]]; then
    cp "$build/nethack-$board.uf2" "$build/nethack_probe.uf2"
fi
"$picotool" info "$build/nethack-$board.uf2"
python3 scripts/pico-memory.py "$build/nethack_probe.elf"
