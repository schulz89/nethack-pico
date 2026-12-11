#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Release archives always correspond to the pinned SDK under .build.
unset PICO_SDK_PATH
scripts/build-linux.sh
scripts/build-pico.sh pico --prepare-only
scripts/build-pico-data.sh
scripts/build-picotool.sh
scripts/build-pico-game.sh pico
scripts/build-pico-game.sh pico2
python3 scripts/package-release.py
