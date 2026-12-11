# NetHack 3.6.7 for PicoCalc

Play NetHack on a ClockworkPi PicoCalc with a standard Raspberry Pi Pico,
Pico H, or Pico 2. The game uses the built-in screen and keyboard and saves
to a FAT32 SD card. No PSRAM upgrade is needed.

## Install

1. Download and extract `nethack-picocalc-beta.zip` from the
   [releases page](https://github.com/schulz89/nethack-pico/releases).
2. Copy the **`NHPROBE` folder inside `sd-card`** to the root of the SD card.
   The resulting path should be `NHPROBE/4E484143/dungeon`. If you're updating
   an existing installation, back up your card and merge the game files
   without overwriting `save/`, `record`, `logfile`, or `xlogfile`.
3. Install the firmware using one of the methods below. Then select
   **Slot 0** and press **Enter**. If the picker can't find the game data,
   check the folder path, reinsert the card, and press **R**.

### Direct boot

If you already use pelrun UF2 Loader, follow the SD loader instructions
below instead. On a Pico or Pico H, direct flashing replaces the loader's
boot entry.

With the PicoCalc off, hold **BOOTSEL** on the Pico module while connecting
the module's own micro-USB port to your computer with a data cable. Copy
the matching file to the root of the drive that appears. The module
reboots automatically.

| Module | BOOTSEL drive | Firmware |
|---|---|---|
| Pico / Pico H (RP2040) | `RPI-RP2` | `nethack-pico.uf2` |
| Pico 2 (RP2350 Arm) | `RP2350` | `nethack-pico2.uf2` |

### pelrun UF2 Loader

Get the bootloader and matching menu file from the same
[pelrun release](https://github.com/pelrun/uf2loader/releases/tag/v2.4.1).
If the loader isn't already installed, copy its bootloader file to the
module's BOOTSEL drive. Copy the menu and NetHack files to the SD paths
below, alongside `NHPROBE/`. Both sets can coexist on the card.

| Module | Bootloader file | SD menu file | SD NetHack file |
|---|---|---|---|
| Pico / Pico H | `bootloader_pico.uf2` | `/BOOT2040.UF2` | `/pico1-apps/nethack-pico.uf2` |
| Pico 2 | `bootloader_pico2.uf2` | `/BOOT2350.UF2` | `/pico2-apps/nethack-pico2.uf2` |

Disconnect the module's USB cable, then power on the PicoCalc while
holding **Up**, **F1**, or **F5**. Select the NetHack UF2 from the menu.

## Play

**Slot 0** is the default game slot. Each slot has its own saves. Use a
separate slot or SD card when switching between Pico and Pico 2:
cross-board save compatibility has not been verified.

| Key | Action |
|---|---|
| **Up / Down** | Select a slot |
| **Enter** | Resume a save or start a regular game |
| **N / Z** | Start or resume a regular / Wizard game |
| **W** | Switch between the larger text and full-map layouts |
| **R** | Refresh the SD list |
| **D** | Erase a save; **Y** confirms, **Esc** cancels |
| **Shift+S** | Save and exit during a game |

For a new regular game, enter a name of up to 16 characters, leave it blank
for **Player**, or press **Esc** to go back. New Wizard games open NetHack's
character selection. A confirmed character death removes that save.

In-game, use **?** for help and **O** to change options. To set defaults for a
slot, place a `.nethackrc` beside its `sysconf`. Existing saves may retain
some options.

### Play over serial

Connect the **PicoCalc case USB-C port** to your computer and open its serial
port at **115200 baud, 8N1, no flow control**. Press **Enter** once if the
picker isn't visible. On Linux, for example:

```sh
picocom -b 115200 --omap crlf /dev/ttyUSB0
```

[Developer documentation](dev/README.md) · [License](LICENSE) ·
[Third-party notices](THIRD_PARTY.md)
