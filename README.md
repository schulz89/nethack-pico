# NetHack 3.6.7 for PicoCalc

**Playable beta** for the stock ClockworkPi PicoCalc with a Raspberry Pi Pico
H (RP2040). A native build is also available for the standard Raspberry Pi
Pico 2 (RP2350 Arm). Play with the built-in screen and keyboard or over serial. Game data
and saves live on the SD card; no PSRAM or extra hardware is required.

## Install

Requirements: PicoCalc with a stock Pico/Pico H or Pico 2, a FAT32-formatted
SD card, and a data-capable micro-USB cable for the Pico module.

| Module | BOOTSEL drive | NetHack firmware |
|---|---|---|
| Pico / Pico H (RP2040) | `RPI-RP2` | `nethack-pico.uf2` (legacy: `nethack-picocalc.uf2`) |
| Pico 2 (RP2350 Arm) | `RP2350` | `nethack-pico2.uf2` |

1. Extract `nethack-picocalc-beta.zip`. Copy the **`NHPROBE` folder inside
   `sd-card`** to the SD card root, then eject the card. The resulting path is
   `NHPROBE/4E484143/dungeon`, not `sd-card/NHPROBE/…`.
   For an update, back up the SD card, then merge the new assets without
   replacing `save/`, `record`, `logfile` or `xlogfile`. The included folder
   itself is for a fresh install.
2. For direct boot, insert the card and connect the **Pico module's micro-USB** while holding its
   BOOTSEL button (including on a fresh Pico 2). Copy the matching UF2 to the
   **root** of the Windows drive in the table. The module reboots automatically.
   If the Pico H already uses pelrun, use the SD loader path below instead.
3. In the picker, select **Slot 0** and press **Enter**. Missing data?
   Check the folder path above, reinsert the card, and press **R**.

**Slot 0** is the release's default SD slot. Numbered slots are other
NetHack directories already on the card; each has independent saves.

Picker: **Up/Down** select, **Enter** resumes or starts regular play,
**N** selects regular mode, **Z** selects Wizard mode, **D** offers to erase a
save, **W** switches between the Tamzen layout and the full map, and **R**
refreshes the SD list. **Y** confirms erase; **Esc** cancels. In game,
**Shift+S** saves and exits. A confirmed death removes that character's save.
When starting a new regular game, enter a character name (up to 16
characters), leave it blank for **Player**, or press **Esc** to return to
the picker. The picker displays the name from the save; Wizard mode
continues to use **wizard**. A new Wizard game started from the picker
opens NetHack’s character selection; the scripted UART test profile still
uses a fixed Valkyrie. Existing Wizard saves restore normally. In the default
three-row handheld status layout, the character name and rank appear on
the third row.

### Optional: install and use pelrun UF2 Loader

The two sets of files can coexist on the same SD card:

| Module | Install to module via BOOTSEL, if needed | SD root | SD application |
|---|---|---|---|
| Pico / Pico H | `bootloader_pico.uf2` | `/BOOT2040.UF2` | `/pico1-apps/nethack-pico.uf2` |
| Pico 2 | `bootloader_pico2.uf2` | `/BOOT2350.UF2` | `/pico2-apps/nethack-pico2.uf2` |

1. Back up your SD card and keep a copy of your current firmware. Get the
   bootloader and its matching menu UF2 from the same
   [pelrun release](https://github.com/pelrun/uf2loader/releases/tag/v2.4.1).
   Install the loader UF2 only if needed; copy the menu and NetHack files
   to the card alongside `NHPROBE/`.
2. Disconnect the module USB cable, then power on the PicoCalc while
   holding **Up**, **F1**, or **F5**. Select the matching NetHack app.

The RP2040 app stays below the loader's top 16 KiB. The SD loader also
preserves its custom boot page at the **bottom** of flash. Direct BOOTSEL
copy on RP2040 replaces that page, so it is **not** an update path for a
loader-equipped Pico H, even though the top of flash is untouched.

On stock Pico 2, pelrun v2.4.1 (and the v2.5 rolling source audited here)
defines an Arm-compatible App partition at physical offsets
`[0x2000, 0x400000)` (4,186,112 bytes). Verify a different loader before
using it: in BOOTSEL, `picotool info -a` should show the loader version and
the `App` range with the `rp2350-arm-s` family. Alternatively inspect its
matching `bootloader_pico2.uf2` with `picotool info -a bootloader_pico2.uf2`.
The Pico 2 NetHack image uses normal Arm Secure app pages at logical XIP
`0x10000000`, **not** absolute physical placement. The ROM places those
pages in App when the matching loader partition is installed; the SD UI
uses the same mapping. The leading RP2350-E10 ignore block is recognized
by the loader and does not program the loader partition. On a blank Pico 2
the app instead boots directly from the flash base. NetHack writes game
state to SD, not module flash.

**Keep saves separate when swapping boards.** Both builds use the same
SD resource format and picked slot, but matching sampled save layouts
are not proof of cross-board restore. Back up the card and use a separate
slot (a fresh eight-hex-digit directory under `NHPROBE/`) or a different SD
card on Pico 2. Do not test with the active Pico H save.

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
32-bit-compatible game data, builds both UF2s, and writes the install ZIP,
corresponding source archive and SHA-256 checksums under `.build/release/`.
For individual rebuilds after generating the shared resources:

```sh
scripts/build-linux.sh
scripts/build-pico.sh pico --prepare-only
scripts/build-pico-data.sh
scripts/build-picotool.sh
PICO_BOARD=pico  scripts/build-pico-game.sh  # .build/arm-pico-game/nethack-pico.uf2
PICO_BOARD=pico2 scripts/build-pico-game.sh  # .build/arm-pico2-game/nethack-pico2.uf2
```

With no board argument or environment variable, `build-pico-game.sh` still
builds the Pico H and writes the legacy `nethack_probe.uf2` too. The build
and packager validate both UF2 families and loader bounds. Publish the
two archives and `SHA256SUMS` together. Desktop saves and resource files
aren't interchangeable with the Pico builds.

### Flash from Fedora WSL

Keep the **module USB** on Windows. Attach **only the PicoCalc case USB-C
UART bridge** to Fedora using [usbipd](dev/README.md#pico-h-two-cable-bootstrap-on-windows).
For a Pico H configured for direct boot, or a Pico 2 with no loader or with
the verified App partition above:

```sh
python3 scripts/flash_pico.py pico
python3 scripts/flash_pico.py pico2
```

PowerShell copies only to an unambiguous BOOTSEL volume for the selected
board after the helper validates the local UF2. If the volume is not yet
mounted, it requests BOOTSEL using `.\picotool.exe reboot -f -u` from
`C:\Users\victo\Documents\picotool-2.2.0-x64-win\picotool`. Override the path
with `--picotool /mnt/c/.../picotool.exe` if needed. A module already in
BOOTSEL does not need picotool to be installed.

### Native build memory and verification

| Bytes | Pico / Pico H | Pico 2 (Arm) |
|---|---:|---:|
| ELF flash payload | 1,596,620 | 1,537,256 |
| Static main SRAM (including alignment) | 174,168 | 174,036 |
| Core-0 stack reserved | 16,384 | 16,384 |
| Heap capacity before allocator overhead | 71,592 | 333,868 |

The heap ends at the stack bottom. Both builds use internal SRAM only;
neither depends on PicoCalc PSRAM. The runtime still reports sampled live
heap and arena peaks, allocation failures, and stack high-water on exit.
These are build measurements, not worst-case runtime usage.

Both native builds and UF2 validations pass; the ILP32 resource signature
matches both targets. Earlier Pico H hardware runs verified LCD, SD,
save/restore at depth 2, and the Oracle (see the [developer notes](dev/README.md)).
On a physical Pico 2, Windows picotool detected pelrun v2.4.1 and verified
the NetHack image by flash readback in the App partition. After a normal
power cycle, the game picker appeared and the case UART reported a
successful LCD readback and zero keyboard I²C errors. The picker did not
find usable SD game data on this run. Windows reported a native USB
descriptor request failure in that loader-backed run. In a separate
standalone test, picotool wrote and verified NetHack with
`load --ignore-partitions -v -x` (intentionally replacing pelrun). NetHack
then accepted `picotool reboot -f -u`, Windows mounted `RP2350`, and the
PowerShell helper successfully copied the UF2. Do not use
`--ignore-partitions` for normal loader-preserving updates.

The standalone Pico 2 regression staged 144 SD files, started a Wizard
game in the LCD layout, descended to depth 2, saved, rebooted via picotool,
and restored at depth 2. It then loaded the Oracle and passed the color
and projectile checks. Peak sampled live heap was 22,652 B, peak arena
26,668 B, and stack high-water 7,960 B. The historical Pico H handheld
regression measured 21,408 B sampled live heap and 7,860 B stack
high-water. Neither run demonstrated worst-case memory use. Actual key
presses and a rerun on the current Pico H build are still pending.

## License and development

[NetHack General Public License](LICENSE). See [third-party notices](THIRD_PARTY.md)
for upstream NetHack, fonts and firmware dependencies.
[Developer notes](dev/README.md) contain hardware automation and feasibility
results. [Memory qualification plan](dev/MEMORY.md) covers longer campaigns;
the beta smoke tests do not establish an upper bound for late-game memory.
