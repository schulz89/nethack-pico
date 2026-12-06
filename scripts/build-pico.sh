#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
board=${1:-pico}
case "$board" in pico|pico2) ;; *) echo "Use pico or pico2" >&2; exit 2;; esac
build="$root/.build/arm-$board"
src="$root/.build/NetHack-NetHack-3.6.7_Released"
[[ -f "$src/include/date.h" ]] || { echo "Run scripts/build-linux.sh first." >&2; exit 1; }
mkdir -p "$build"
sdk=${PICO_SDK_PATH:-"$root/.build/pico-sdk-2.1.1"}
if [[ ! -d $sdk && -z ${PICO_SDK_PATH:-} ]]; then
    archive=.build/pico-sdk.tar.gz
    if [[ ! -f $archive ]]; then
        curl -fL https://codeload.github.com/raspberrypi/pico-sdk/tar.gz/refs/tags/2.1.1 -o "$archive.part"
        mv "$archive.part" "$archive"
    fi
    sha256sum -c <<< "179c5531e75ac7f82d0679e70b6e8881f871738dc0ef17baf3b4ff4679291c41  $archive"
    tar -xf "$archive" -C .build
fi
cat > "$build/objects.mk" <<'MAKE'
probe-objects:
	@printf '%s\n' $(HOBJ)
MAKE
make -s --no-print-directory -C "$src/src" -f Makefile -f "$build/objects.mk" \
    REGEXOBJ=pmatchregex.o probe-objects > "$build/objects.txt"
python3 - "$src" "$build" <<'PY'
import shutil
import sys
from pathlib import Path

source, build = map(Path, sys.argv[1:])
directories = ("src", "sys/share", "sys/unix", "win/tty")
headers = build / "include"
shutil.copytree(source / "include", headers, dirs_exist_ok=True)
config = headers / "config.h"
text = config.read_text()
original = "#if defined(UNIX) && !defined(ZLIB_COMP) && !defined(COMPRESS)"
assert text.count(original) == 1
config.write_text(text.replace(original, "#if 0 /* PicoCalc port, 2026-12-05: no external compressor */"))
with (build / "sources.cmake").open("w") as output:
    print("set(NH_SOURCES", file=output)
    for obj in (build / "objects.txt").read_text().split():
        if obj in ("ioctl.o", "unixtty.o"):
            continue  # replaced by the UART terminal adapter
        candidates = [source / directory / Path(obj).with_suffix(".c")
                      for directory in directories]
        matches = [candidate for candidate in candidates if candidate.is_file()]
        if len(matches) != 1:
            raise SystemExit(f"{obj}: expected one source, got {matches}")
        print(f'    "{matches[0]}"', file=output)
    print(")", file=output)
PY
if [[ ${2:-} == --prepare-only ]]; then
    exit
fi
cmake -S pico -B "$build" -G Ninja -DPICO_BOARD="$board" -DPICO_SDK_PATH="$sdk" \
    -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DNH_SOURCE_LIST="$build/sources.cmake" -DNH_SIZE_ONLY=OFF
cmake --build "$build" --target serial_probe
if cmake --build "$build" --target nethack_probe > "$build/strict-link.log" 2>&1; then
    echo "Strict link succeeded; inspect the storage backend before running."
else
    cat "$build/strict-link.log"
    if ! grep -q 'undefined reference' "$build/strict-link.log"; then
        exit 1
    fi
    cmake -B "$build" -S pico -DNH_SIZE_ONLY=ON
    cmake --build "$build" --target nethack_probe
    mv "$build/nethack_probe.elf" "$build/nethack_size_only.elf"
    mv "$build/nethack_probe.map" "$build/nethack_size_only.map"
fi
