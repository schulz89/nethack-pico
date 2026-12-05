#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
sdk_headers=$root/.build/arm-pico/include
host=$root/.build/NetHack-NetHack-3.6.7_Released
target=$root/.build/ilp32/NetHack-NetHack-3.6.7_Released
stage=$root/.build/pico-data
[[ -f "$sdk_headers/config.h" && -f "$host/include/date.h" ]] || {
    echo "Run build-linux.sh and build-pico.sh pico first." >&2; exit 1;
}
# Normally use system multilib; an extracted Fedora glibc-devel.i686 can
# supply headers/start files without a system install.
compiler="gcc -m32 -malign-double -funsigned-char -std=gnu17"
if [[ -n ${NH_I686_SYSROOT:-} ]]; then
    compiler+=" -B$NH_I686_SYSROOT/usr/lib/ -isystem $NH_I686_SYSROOT/usr/include -fno-link-libatomic"
fi
mkdir -p "$stage" "$root/.build/ilp32"
[[ -d "$target" ]] || tar -xf "$root/.build/nethack.tar.gz" -C "$root/.build/ilp32"
for dir in src util dat; do
    cp "$host/$dir/Makefile" "$target/$dir/Makefile"
done
# Match NOMAIL, internal compression, and the embedded data schema. The
# other copied header change disables the external Unix compressor.
cp "$sdk_headers/config.h" "$target/include/config.h"
flags="-O2 -I../include -DNOMAIL -DNOSHELL"
make -C "$target/util" CC="$compiler" CFLAGS="$flags" YACC='bison -y' makedefs dgn_comp lev_comp
make -C "$target/dat" CC="$compiler" CFLAGS="$flags" all
# Capture an ABI signature from both compilers and compare the bytes. These
# are native-layout records in the shipped data or the version sanity check.
"$root/scripts/check-data-abi.sh" "$target/include" "$sdk_headers" "$stage" "$compiler"
mkdir -p "$stage/include"
for header in date.h onames.h pm.h vis_tab.h; do
    cp "$target/include/$header" "$stage/include/$header"
done
for src in "$root/.build/linux/games/lib/nethackdir/"*; do
    [[ -f "$src" ]] || continue
    name=${src##*/}
    case "$name" in
        nethack|recover|sysconf) continue ;;
        *.lev|dungeon|quest.dat|data|oracles|rumors|bogusmon|engrave|epitaph|options)
            src="$target/dat/$name" ;;
    esac
    cp "$src" "$stage/$name"
done
printf 'WIZARDS=player\n' > "$stage/sysconf"
