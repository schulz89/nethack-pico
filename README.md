# NetHack 3.6.7 for PicoCalc

**Playable beta** for the stock ClockworkPi PicoCalc with a Raspberry Pi Pico H
(RP2040). Play with the built-in screen and keyboard or over serial. Game data
and saves live on the SD card; no PSRAM or extra hardware is required.

## Install

Requirements: stock PicoCalc/Pico H, a FAT32-formatted SD card, and a
data-capable micro-USB cable for the Pico module.

1. Extract `nethack-picocalc-beta.zip`. Copy the **`NHPROBE` folder inside
   `sd-card`** to the SD card root, then eject the card. The resulting path is
   `NHPROBE/4E484143/dungeon`, not `sd-card/NHPROBE/…`.
   For an update, back up the SD card, then merge the new assets without
   replacing `save/`, `record`, `logfile` or `xlogfile`. The included folder
   itself is for a fresh install.
2. Insert the card. Connect the **Pico module's micro-USB** while holding its
   BOOTSEL button. Copy **`nethack-picocalc.uf2`** to the `RPI-RP2` drive.
   The Pico reboots automatically. This replaces the module's existing
   firmware, not the contents of the SD card.
3. In the picker, select **Main game** and press **Enter**. Missing data?
   Check the folder path above, reinsert the card, and press **R**.

**Main game** is the release's default SD slot. Numbered slots are other
NetHack directories already on the card; each has independent saves.

Picker: **Up/Down** select, **Enter** resumes or starts regular play,
**N** selects regular mode, **Z** selects Wizard mode, **D** offers to erase a
save, **W** switches between the Tamzen layout and the full map, and **R**
refreshes the SD list. **Y** confirms erase; **Esc** cancels. In game,
**Shift+S** saves and exits. A confirmed death removes that character's save.
The Tamzen layout shortens the rank title to leave room for the attributes.

Defaults follow the [Debian console profile](https://sources.debian.org/src/nethack/3.6.7-1/debian/console/nethackrc.console/)
for pet highlighting, the HP bar, fixed inventory letters, inventory colors
and gold-only autopickup. To override them for a slot, put a `.nethackrc`
beside its `sysconf` and relaunch. An existing save may retain some
gameplay options; use **O** in-game to change those.

For serial play, connect the **PicoCalc mainboard USB-C** serial bridge at
**115200 baud, 8N1, no flow control**. Press **Enter** once if the picker
isn't visible. Serial shortcuts don't need a trailing Enter. On Linux:

```sh
picocom -b 115200 --omap crlf /dev/ttyUSB0
```

## Build from source

Use x86-64 Linux or WSL2 with support for running 32-bit x86 binaries. Install:

- Host GCC/G++ with `gcc -m32` and 32-bit glibc development libraries.
- ARM bare-metal GCC/G++ (`arm-none-eabi-*`), binutils and newlib.
- Bash, Python 3, curl, tar, coreutils, make, CMake, Ninja, bison, flex, gzip,
  ncurses development libraries and xterm terminfo.

From the repository or corresponding source archive:

```sh
scripts/build-release.sh
```

The script pins and verifies the upstream source archives, generates
32-bit-compatible game data, builds the UF2, and writes the install ZIP,
corresponding source archive and SHA-256 checksums under `.build/release/`.
Publish the two archives and `SHA256SUMS` together. The ARM firmware and SD
data must come from the same build; desktop saves and data aren't portable.

## License and development

[NetHack General Public License](LICENSE). See [third-party notices](THIRD_PARTY.md)
for upstream NetHack, fonts and firmware dependencies.
[Developer notes](dev/README.md) contain hardware automation and feasibility
results. [Memory qualification plan](dev/MEMORY.md) covers longer campaigns;
the beta smoke tests do not establish an upper bound for late-game memory.
