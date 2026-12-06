#!/usr/bin/env bash
# Build the host-only UF2 converter; device access is not required.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
sdk=${PICO_SDK_PATH:-"$root/.build/pico-sdk-2.1.1"}
[[ -f "$sdk/pico_sdk_init.cmake" ]] || { echo "Run scripts/build-pico.sh pico --prepare-only first." >&2; exit 1; }
archive=.build/picotool.tar.gz
if [[ ! -f $archive ]]; then
    curl -fL https://codeload.github.com/raspberrypi/picotool/tar.gz/refs/tags/2.1.1 -o "$archive.part"
    mv "$archive.part" "$archive"
fi
sha256sum -c <<< "19200c6dc4be5acd6fb53de3d7f35c826af596c18879d56f214b795300100260  $archive"
[[ -d .build/picotool-2.1.1 ]] || tar -xf "$archive" -C .build
cmake -S .build/picotool-2.1.1 -B .build/picotool-host -G Ninja \
    -DPICO_SDK_PATH="$sdk" -DPICOTOOL_NO_LIBUSB=1
cmake --build .build/picotool-host --target picotool
