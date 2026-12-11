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
objcopy -O binary --only-section=.data_abi "$out/data-abi-32.o" "$out/data-abi-32.bin"
for target in pico:cortex-m0plus pico2:cortex-m33; do
    board=${target%:*}
    cpu=${target#*:}
    arm-none-eabi-gcc -std=gnu17 -mcpu="$cpu" -mthumb "${flags[@]}" \
        -I"$checked_headers" -c scripts/data-abi.c -o "$out/data-abi-$board.o"
    arm-none-eabi-objcopy -O binary --only-section=.data_abi \
        "$out/data-abi-$board.o" "$out/data-abi-$board.bin"
    arm-none-eabi-objcopy -O binary --only-section=.save_abi "$out/data-abi-$board.o" "$out/data-abi-$board-save.bin"
    cmp "$out/data-abi-32.bin" "$out/data-abi-$board.bin"
    echo "ILP32 generator and $board ($cpu) data ABI signatures match."
done
cmp "$out/data-abi-pico-save.bin" "$out/data-abi-pico2-save.bin"
echo "Sampled Pico and Pico 2 save record layouts match."
