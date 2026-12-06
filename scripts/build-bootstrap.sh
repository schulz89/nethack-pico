#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
sdk=${PICO_SDK_PATH:-"$root/.build/pico-sdk-2.1.1"}
[[ -f "$sdk/pico_sdk_init.cmake" ]] || { echo "Run scripts/build-pico.sh pico first to fetch the SDK." >&2; exit 1; }
revision=86ad6e56c1700e85f1c5678607a762cfe3aa2f47
archive=.build/tinyusb.tar.gz
tinyusb="$root/.build/tinyusb-$revision"

if [[ ! -f "$tinyusb/src/tusb.h" ]]; then
    mkdir -p .build
    if [[ ! -f "$archive" ]]; then
        curl -fL "https://codeload.github.com/hathach/tinyusb/tar.gz/$revision" -o "$archive.part"
        mv "$archive.part" "$archive"
    fi
    sha256sum -c <<< "9f43fd2a745e2543a42ac79b99774c24155e6ef1e0d2ae3cb16ed4ffacf5c517  $archive"
    tar -xf "$archive" -C .build
fi

build="$root/.build/arm-pico-bootstrap"
target=pico_h_bootstrap
fatfs=
linker=
case "${1:-echo}" in
    echo) ;;
    sd)
        target=pico_h_sd_probe
        revision=196016f525e5b9c161f2b965ddd3045a4ef87649
        archive=.build/fatfs-spi.tar.gz
        fatfs="$root/.build/no-OS-FatFS-SD-SPI-RPi-Pico-$revision"
        if [[ ! -d $fatfs ]]; then
            if [[ ! -f $archive ]]; then
                curl -fL "https://codeload.github.com/carlk3/no-OS-FatFS-SD-SPI-RPi-Pico/tar.gz/$revision" -o "$archive.part"
                mv "$archive.part" "$archive"
            fi
            sha256sum -c <<< "be9a2ab7badf49a7ec1f0eef004233f943e91bd0455fc4ce0bbe6d584d1badf0  $archive"
            tar -xf "$archive" -C .build
        fi
        mkdir -p "$build"
        linker="$build/stack-in-ram.ld"
        python3 scripts/pico-stack.py \
            "$sdk/src/rp2_common/pico_crt0/rp2040/memmap_default.ld" "$linker"
        ;;
    *) echo "Use echo or sd" >&2; exit 2 ;;
esac
if [[ ${2:-} == --prepare-only ]]; then
    exit
fi
cmake -S pico -B "$build" -G Ninja -DPICO_BOARD=pico -DPICO_SDK_PATH="$sdk" \
    -DPICO_TINYUSB_PATH="$tinyusb" -DCMAKE_BUILD_TYPE=MinSizeRel -DNH_BOOTSTRAP_ONLY=ON \
    -DNH_FATFS_PATH="$fatfs" -DNH_STACK_LINKER_SCRIPT="$linker"
cmake --build "$build" --target "$target"

if [[ -x "$root/.build/picotool-host/picotool" ]]; then
    picotool="$root/.build/picotool-host/picotool"
else
    picotool=picotool
fi
"$picotool" uf2 convert "$build/$target.elf" "$build/$target.uf2" --family rp2040
"$picotool" info "$build/$target.uf2"
