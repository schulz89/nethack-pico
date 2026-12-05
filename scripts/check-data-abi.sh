#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
host_include=$1
arm_include=$2
out=$3
read -ra native_cc <<< "$4"
checked_headers="$out/abi-include"
mkdir -p "$checked_headers"
cp -a "$arm_include/." "$checked_headers/"
for header in onames.h pm.h; do
    cp "$host_include/$header" "$checked_headers/$header"
done
flags=(-DNOMAIL -DNOSHELL -DAVOID_WIN_IOCTL)
"${native_cc[@]}" "${flags[@]}" -I"$host_include" -c scripts/data-abi.c -o "$out/data-abi-32.o"
arm-none-eabi-gcc -std=gnu17 -mcpu=cortex-m0plus -mthumb "${flags[@]}" \
    -I"$checked_headers" -c scripts/data-abi.c -o "$out/data-abi-arm.o"
objcopy -O binary --only-section=.data_abi "$out/data-abi-32.o" "$out/data-abi-32.bin"
arm-none-eabi-objcopy -O binary --only-section=.data_abi "$out/data-abi-arm.o" "$out/data-abi-arm.bin"
cmp "$out/data-abi-32.bin" "$out/data-abi-arm.bin"
echo "ILP32 generator and RP2040 data ABI signatures match."
