#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
mkdir -p .build
tag=NetHack-3.6.7_Released
archive=.build/nethack.tar.gz
if [[ ! -f $archive ]]; then
    curl -fL "https://codeload.github.com/NetHack/NetHack/tar.gz/refs/tags/$tag" -o "$archive.part"
    mv "$archive.part" "$archive"
fi
sha256sum -c <<< "018c9b170128f86a0ed70be487dc40c86e823d9f3689652eb60a140e24974439  $archive"
src=".build/NetHack-$tag"
[[ -d $src ]] || tar -xf "$archive" -C .build
cd "$src"
if command -v awk >/dev/null; then
    sh sys/unix/setup.sh sys/unix/hints/linux-minimal
else
    # The linux-minimal hints consist of a PRE section only.
    python3 - <<'PY'
from pathlib import Path

hints = Path("sys/unix/hints/linux-minimal").read_text().split("#-PRE\n")[1]
for name in ("top", "dat", "doc", "src", "utl"):
    output = Path("Makefile" if name == "top" else f"{'util' if name == 'utl' else name}/Makefile")
    base = Path(f"sys/unix/Makefile.{name}").read_text()
    output.write_text(f"MAKEFILE_{name.upper()}=1\n" + hints + base)
PY
fi
# Upstream recursive data generation is not safe with parallel install.
make -j1 PREFIX="$root/.build/linux" CC="${CC:-gcc} -std=gnu17" \
    CFLAGS="-g -O2 -I../include -DCOMPRESS='\"$(command -v gzip)\"' -DCOMPRESS_EXTENSION='\".gz\"'" YACC='bison -y' install
# linux-minimal does not install the required sysconf.
printf 'WIZARDS=%s\n' "$(id -un)" > "$root/.build/linux/games/lib/nethackdir/sysconf"
