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
2. For direct boot, insert the card and connect the **Pico module's micro-USB** while holding its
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
When starting a new regular game, enter a character name (up to 16
characters), leave it blank for **Player**, or press **Esc** to return to
the picker. The picker displays the name from the save; Wizard mode
continues to use **wizard**. On the handheld's default three-row status
layout, the character name and rank appear on the third row.

### Optional: install and use pelrun UF2 Loader

The same NetHack UF2 supports direct boot and
[pelrun UF2 Loader](https://github.com/pelrun/uf2loader#installation) on the
stock Pico H (RP2040). To use the loader instead of step 2 above:

1. Back up the SD card, and keep a copy of your current firmware if you
   want to return to it. From the [UF2 Loader releases](https://github.com/pelrun/uf2loader/releases/latest),
   get matching `bootloader_pico.uf2` and `BOOT2040.UF2` files.
2. Alongside the existing `NHPROBE/` game data, put `BOOT2040.UF2` in the SD
   root and `nethack-picocalc.uf2` in `pico1-apps/` on the card.
3. Flash **`bootloader_pico.uf2`**, not the NetHack UF2, to `RPI-RP2` via
   the Pico module's micro-USB BOOTSEL connection. Disconnect micro-USB,
   then power on the PicoCalc while holding **Up**, **F1**, or **F5**.
   Select NetHack from the loader menu.

Installing the loader changes the Pico's firmware; switching apps programs
flash, it does not run NetHack from RAM. The NetHack build leaves the
loader's top 16 KiB of flash unused and does not write onboard flash during
play. SD game data and saves use the same paths in either boot method.
On RP2040, avoid the direct BOOTSEL install step once using the loader:
it can replace the boot entry. If needed, use the physical BOOTSEL button
to reinstall the loader or return to a direct-boot firmware.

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
The build and packager check that every UF2 page stays below the RP2040
loader's reserved flash region.
Publish the two archives and `SHA256SUMS` together. The ARM firmware and SD
data must come from the same build; desktop saves and data aren't portable.

## License and development

[NetHack General Public License](LICENSE). See [third-party notices](THIRD_PARTY.md)
for upstream NetHack, fonts and firmware dependencies.
[Developer notes](dev/README.md) contain hardware automation and feasibility
results. [Memory qualification plan](dev/MEMORY.md) covers longer campaigns;
the beta smoke tests do not establish an upper bound for late-game memory.
