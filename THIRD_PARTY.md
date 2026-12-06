# Source and license notices

This is a modified port of [NetHack 3.6.7](https://github.com/NetHack/NetHack/tree/NetHack-3.6.7_Released),
not an official NetHack release. The game, its data, and this port are
distributed under the [NetHack General Public License](LICENSE)
(Copyright 1989 M. Stephenson and other upstream contributors). Build scripts
retain upstream notices and identify modifications in generated copies.

| Component | Source | Terms |
|---|---|---|
| Raspberry Pi Pico SDK | [2.1.1](https://github.com/raspberrypi/pico-sdk/tree/2.1.1) | BSD-3-Clause and component notices |
| TinyUSB | [SDK-pinned revision](https://github.com/hathach/tinyusb/tree/86ad6e56c1700e85f1c5678607a762cfe3aa2f47) | MIT |
| FatFs SPI adaptation | [Carl Kugler's driver](https://github.com/carlk3/no-OS-FatFS-SD-SPI-RPi-Pico/tree/196016f525e5b9c161f2b965ddd3045a4ef87649) | Apache-2.0 |
| FatFs filesystem | [ChaN FatFs](https://elm-chan.org/fsw/ff/) | FatFs license, retained in the driver archive |
| Tamzen 6×12 | [Suraj N. Kurapati / Scott Fial](https://github.com/sunaku/tamzen-font/tree/3255e8259bc9b880c60ab8b737ec8aa574e00d75) | [Tamzen and Tamsyn notices](licenses/TAMZEN.txt) |
| Tom Thumb | [Adafruit GFX font source](https://github.com/adafruit/Adafruit-GFX-Library/blob/1.12.4/Fonts/TomThumb.h) | [BSD-3-Clause and attribution](licenses/TOM-THUMB.txt) |
| picotool (build-time UF2 converter only) | [2.1.1](https://github.com/raspberrypi/picotool/tree/2.1.1) | BSD-3-Clause |

LCD register settings and the keyboard protocol were referenced from
[ClockworkPi's PicoCalc examples](https://github.com/clockworkpi/PicoCalc/tree/4961fb991cd24b1c85712ab777bd940973951568/Code).
The release ZIP includes the firmware dependency notices; the corresponding
source archive includes the pinned dependency archives and all port sources.
