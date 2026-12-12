# NetHack 3.6.7 for PicoCalc: developer notes

See the [beta README](../README.md) for installation and play.
This document covers firmware builds, flashing, hardware tests, and feasibility measurements.

The Windows BOOTSEL-copy automation below assumes **direct boot**. Do not
use it to update the app on a Pico H with pelrun UF2 Loader installed; copy
the game UF2 to the SD card's `pico1-apps/` directory instead. To recheck
the stock Pico flash boundary from the project root:

```sh
python3 scripts/pico_uf2.py .build/arm-pico-game/nethack-pico.uf2
python3 scripts/pico_uf2.py --board pico2 .build/arm-pico2-game/nethack-pico2.uf2
PYTHONPATH=scripts python3 dev/tests/test-pico-uf2.py
```

Beta regression notes: the PicoCalc has one game process. The handheld
build bypasses Unix's advisory score-file open because FatFs disallows
opening that file again while it is writable. FatFs protection and
NetHack's per-game level lock remain enabled. Launch checks the required
SD data and initializes missing score/log files before creating a level
lock. Recovery still asks before discarding an interrupted game.

**Original feasibility verdict:** Native NetHack 3.6.7 runs on the stock Pico H (RP2040). On physical hardware, the port took the stairs to depth 2, saved to SD, reset, restored at depth 2, and loaded the Oracle. The handheld build adds a local screen and keyboard while retaining the UART path. It uses a larger stack in internal SRAM and a single-user FatFs adapter, not an engine rewrite. Late-game memory headroom remains unproven; The initial feasibility test did not include Pico 2.

Hardware capacities: [Pico/Pico H](https://www.raspberrypi.com/products/raspberry-pi-pico/) has 2 MiB flash and 264 KiB SRAM; [Pico 2](https://www.raspberrypi.com/products/raspberry-pi-pico-2/) has 4 MiB flash and 520 KiB SRAM. On both, the SDK default linker map separates two 4 KiB scratch banks from main SRAM. The [PicoCalc mainboard](https://www.clockworkpi.com/picocalc) adds 8 MB PSRAM and an SD slot; **none of the PSRAM is counted as C heap, static storage, or stack**.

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
32-bit-compatible game data, builds both UF2s, and writes the install ZIP with one UF2 per board,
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
UART bridge** to Fedora using [usbipd](#pico-h-two-cable-bootstrap-on-windows).
For a Pico H configured for direct boot, or a Pico 2 with no loader or with
the verified App partition below:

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

### pelrun flash layout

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

### Pico 2: SD error after launching from pelrun

If the NetHack picker says **Cannot read SD card**, the app has already
started. That message means FatFs could not mount the card or read the
`NHPROBE` directory, not that the game resources are missing. A successful
mount with no usable slots instead shows **No NetHack data on SD**.

After selecting NetHack in pelrun and seeing the error, turn the PicoCalc
fully off with the Pico module USB disconnected, then turn it back on
without holding a menu key. This boots the already-installed App
partition without first running the SD menu, and does not replace the
loader or change any saves. If this works but selecting NetHack in pelrun
fails with the same card and UF2, the menu-to-app warm reboot is the
distinguishing condition. Pressing **R** in the picker retries the scan
without a power cycle.

For a diagnostic build, capture the PicoCalc case UART at 115200 baud
during both launches. NetHack logs the failing SD operation, numeric
FatFs result (for example, 1 = disk I/O error, 3 = not ready,
13 = no recognized filesystem), and elapsed milliseconds on a scan
failure. Include the loader and matching menu versions in the report.

The Pico 2 build uses SPI polling for SD transfers by default after a
polling test build resolved the reported stall. Pico / Pico H still
uses DMA. This changes the transfer path, not FatFs or the SD format.
To compare against DMA on the same Pico 2, build:

```sh
NH_SD_NO_DMA=OFF scripts/build-pico-game.sh pico2
```

This writes the comparison image to
`.build/arm-pico2-game-sd-override/nethack-pico2.uf2`, separate from
the default build.

## Native build memory and verification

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
save/restore at depth 2, and the Oracle (see the historical results below).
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

## Current dual-target regression

See [native build memory and verification](#native-build-memory-and-verification)
for the build measurements. The RP2350 port uses the
same LCD SPI1, keyboard I²C, SD SPI0 and UART0 routing. Pico 2 uses
polling rather than DMA for SD transfers. In place of the pinned FatFs
dependency's RP2040-only RTC backend, Pico 2 uses SDK
uptime added to the same synthetic epoch.

For a direct-boot board, the game harness copies the selected UF2,
validates UART startup, stages a fresh isolated playground, descends,
saves, reboots through USB BOOTSEL, and restores. To test a loader-equipped
Pico H without replacing its loader, first launch the staged SD app from
the loader menu, leave it at the game picker, and add `--serial-only` to
reboot from UART instead of reflashing.

```sh
python3 dev/tests/test-picocalc-game.py --board pico --serial-only \
    --all-assets --oracle --throw-check --local-layout --color-check
python3 dev/tests/test-picocalc-game.py --board pico2 \
    --all-assets --oracle --throw-check --local-layout --color-check
```

Check the actual keyboard separately: at the picker, use the PicoCalc
arrow keys and Enter on the disposable slot, confirm the LCD responds,
then use Shift+S and Y to save. Do not select or erase the active save.

## Historical measured results

### Serial baseline on physical Pico H

- The SD/memory probe created a new 8 KiB file, synced and closed it, then reflashed and read it back with the same FNV-1a checksum (`5c7b7fc5`). With 154,440 extra bytes of static SRAM deliberately reserved, it held a filled 64 KiB allocation throughout the SD operations. It reported an 80,268-byte heap span and a 1,996-byte stack watermark out of 16,384 bytes. These are **probe** measurements, not a measurement of the game.
- The native game uses the same stock SPI SD slot and a separate SD playground per test. The firmware places a 16 KiB core-0 stack at the top of main SRAM; its newlib heap stops below that reservation. The programmer stays on Windows while gameplay and test logs go over UART to Fedora. No external PSRAM, LCD, or keyboard was used.
- Assets were regenerated by 32-bit Linux tools with the target's `NOMAIL` profile. The build compares sizes and selected offsets for dungeon and quest records and version-sanity structures against GCC for Cortex-M0+. It replaces the generated object/monster IDs as well as the version header; using the original Linux IDs offset the tables by one and made native startup fail.
- The full on-device run staged 144 files (1,277,886 bytes) on SD. After restoring at depth 2, it loaded the Oracle special level at depth 5 and saved again. The harness checked the uploaded content checksums and saw no special-level fallback or version error. Wizard mode located the random stairs and reached the Oracle; the first descent used the actual stairs.

| Native Pico H measurement | Bytes |
|---|---:|
| Flash payload, including UART, USB reset and SD/FatFs code | 1,583,868 |
| Static main SRAM through `__end__` | 166,676 |
| Core-0 stack reserved in main SRAM | 16,384 |
| Heap span after static SRAM and stack reservation | 79,084 |
| Largest sampled live heap, including Oracle visit | 21,324 |
| Largest sampled allocator arena | 25,836 |
| Stack watermark, new game through descent and save | 7,796 |
| Stack watermark, restore through Oracle visit and save | 5,064 |

The heap readings are newlib `mallinfo` samples at input/file I/O and exit,
not a proof of maximum live allocation at every instruction. Stack values
are on-device watermarks for those runs. No allocation failure was observed.
Pico 2's additional memory is not needed for this tested sequence.

### Handheld build on physical Pico H

The same test passed starting in the 80×26 LCD layout and restoring in
the 80×24 UART layout, using the same SD save. The harness supplied keys
over UART for both halves and verified that gameplay sent LCD redraws
(not just the launcher). A separate test used UART arrows and Enter to
select and restore a disposable save, then returned to the picker after
saving. A separate LCD RAM readback saw the expected
white launcher title background and black margin. The initial full
26-row flush was 180 ms; that is not a measurement of ordinary
key-to-display latency. Map readability and physical key feel need
hands-on verification.

| Handheld build measurement | Bytes |
|---|---:|
| Flash payload, with cursor and both LCD layouts | 1,591,948 |
| Static main SRAM | 172,776 |
| Heap span with the 16 KiB stack reserved | 72,984 |
| Largest sampled live heap in the 64-column → UART regression | 21,408 |
| Highest stack watermark in that regression | 7,860 |

Projectile regression: on the initial build a leftward dagger throw leaked
five literal `$<50>` terminal padding directives. Replaying the UART
stream showed 22 map cells that disagreed with an immediate full redraw.
With the adapter consuming the padding directive, replaying the same
leftward throw showed zero disagreements in both the 64- and 80-column layouts.
The on-device targeting test also moved the LCD cursor overlay.
The later animation regression counted three intermediate LCD updates
during a dagger throw. A separate disposable-game run verified the first
serial Enter redraw, erase cancellation and confirmation, Wizard launch,
and deletion on confirmed death after deliberately keeping the Wizard
save during restore.

### Reproduce the physical tests

Use the [two-cable setup](#pico-h-two-cable-bootstrap-on-windows) and close any serial terminal first. The host harness waits for exactly one BOOTSEL volume, copies the image, and waits for the new UART banner. It refuses to overwrite an existing upload destination. Each SD probe run leaves one uniquely named `.NHP` fixture; each game run leaves its own `NHPROBE/<eight-hex-digit-ID>` directory on the SD card. Rerunning does not replace other directories or the stock files.

```sh
# From the project root in Fedora WSL; adjust this to your Windows install.
picotool='/mnt/c/path/to/picotool.exe'
scripts/build-bootstrap.sh sd
PYTHONDONTWRITEBYTECODE=1 python3 dev/tests/test-picocalc-sd.py --picotool "$picotool"

# GCC must be able to build and run i686 Linux programs (-m32).
# In a sandbox that blocks executing i686 binaries, run this in your WSL shell.
scripts/build-linux.sh
scripts/build-pico.sh pico
scripts/build-pico-data.sh
scripts/build-pico-game.sh
PYTHONDONTWRITEBYTECODE=1 python3 dev/tests/test-picocalc-game.py \
    --picotool "$picotool" --all-assets --oracle --throw-check
```

On Fedora with the 32-bit glibc runtime installed but no development files, the generator can use workspace-local development headers/start files instead. Download the matching `glibc-devel.i686` RPM, unpack it with `rpm2archive - < package.rpm | tar -xz -C <sysroot>`, and in that extracted `usr/lib/libc.so` linker script point `/usr/lib/libc_nonshared.a` at the extracted archive. Run `NH_I686_SYSROOT=/absolute/path/to/sysroot scripts/build-pico-data.sh`. This is what was used on this WSL host; nothing was installed system-wide for the generators.

### Play on the PicoCalc or over UART

The handheld firmware opens an SD game picker on the PicoCalc's 320×320
screen. Use **Up/Down** to pick a staged playground and **Enter** to play.
The picker is mirrored to serial: Up/Down and Enter work there too. The
UART has no cable-attach event, so if you open the terminal after boot,
press **Enter once** to show the picker without launching a game. Press
Enter again to launch the selected entry. `?` then Enter also redraws it.
The full-data playground `43703821` contains the existing Oracle save.
Enter prefers the regular save if present, then the existing wizard save;
**N** starts or resumes the regular character and **Z** starts or resumes
the wizard character. **D** opens a confirmation to erase a save; when
both profiles have saves, choose **N** or **Z** first. **Y** confirms and
**Esc** cancels. Erasing a save leaves the other profile, game files and
scores alone. The displayed letter shortcuts work immediately over UART
as well as on the keyboard; no Enter is needed. Use uppercase **R** to refresh
the list. If no games are staged, use the UART
provisioning commands above to put game data on the SD card.

Local play defaults to **53×26** text cells with the regular
[Tamzen](https://github.com/sunaku/tamzen-font) **6×12** bitmap and a following
map viewport. Use **W** in the picker to toggle **80×26** full-map mode
with 4×12-pixel cells. Both use a three-line status layout
and a visible amber underline cursor, including when selecting a map
location with `/`. If you need to refresh the whole screen, use **Ctrl+R**.
The LCD driver sends changed row spans from a cell grid and one scanline
buffer, with no full framebuffer or PSRAM. Local play enables color by
default: the LCD and UART mirror render NetHack's ANSI foreground colors
and bright variants. The normal serial layout still starts without color;
it can be enabled in NetHack's options. The stock I²C keyboard sends
ordinary NetHack commands; arrows
map to `h/j/k/l`, with `y/u/b/n` for diagonals. Shift+S saves. After the
game exits, **Enter** returns to the picker by resetting the Pico.

Projectile and beam animations flush each intermediate LCD frame and wait
32 ms before advancing. This delay is only applied where NetHack requests
an animation delay, not to ordinary movement.

Open the PicoCalc UART bridge in Fedora with
`picocom -b 115200 --omap crlf /dev/ttyUSB0`. The output mapping makes Enter
send LF, which the firmware command console expects. At the **Pico H
NetHack SD console ready** banner, type `root 43703821` and press Enter.
This is the ID of the full-data playground from the hardware test; for
another staged test use its printed ID. Once you see `ROOT OK`, type `play`
and press Enter. The loader does not echo typed commands. The prototype
starts a fixed wizard-mode Valkyrie and restores her SD save if present.
`play normal` starts or resumes the regular character. UART stays available
while the local game is running and mirrors its output; use at least 26
terminal rows when mirroring the local layout. The two input paths feed the
same game, not separate sessions.

After saving and exiting with `S`, the firmware prints `NH EXIT`. Enter on
UART or the keyboard returns to the picker and the serial command console.
The USB reset interface also remains available for reflashing.

Regular NetHack already consumes a save when it restores successfully.
Wizard mode still allows keeping a save for development, but an actual,
confirmed death now removes that saved character too. Refusing a wizard
death or surviving via life-saving does not delete the save. If the SD
card cannot remove a file, the game reports the failure instead of
claiming it was deleted.

To exercise the LCD layout with the automated hardware regression, add
`--local-layout` to `dev/tests/test-picocalc-game.py`. It starts the 26-row
game, drives it over UART, then restores using the normal 24-row serial
layout. Add `--color-check` to require distinct ANSI foreground colors in
the local game output. `panel` at the serial command console reports LCD update timing,
LCD launcher readback, and keyboard I²C counters. For a host-only check of
the supported ANSI sequences, run:

```sh
gcc -std=c17 -Wall -Wextra -Werror -Ipico dev/tests/test-terminal.c \
    pico/text_terminal.c -o .build/test-terminal
.build/test-terminal
```

### Linux x86-64

The upstream TTY build passed a scripted PTY test: start a new Valkyrie at depth 1, reveal the random map in wizard mode, teleport **within** level 1 onto the down staircase, descend normally with `>`, save, exit, and start a second process that loads the save at depth 2. The test checks both the descent and restore messages and verifies a nonempty save file. There are no engine source changes on Linux; wizard access is limited to the build user in the isolated test playground.

See the new-game and restore numbers in the test output. Across the instrumented runs, NetHack's sampled Linux RSS was about 5 MiB, the early-game gzip save was about 10 KiB, and glibc allocator accounting peaked at roughly 62–72 KiB in use and 132 KiB reserved per invocation. The allocator values are sampled at intercepted allocation/free calls and include allocator bookkeeping; they are **not** a measurement of ARM heap use. Linux RSS includes code, libc, shared mappings, etc. and is not a microcontroller RAM requirement. Dungeon generation is random, so these are not worst-case values.

### Initial size-only builds: Pico SDK 2.1.1, arm-none-eabi GCC 15.2, `-Os`

| Measurement (bytes) | Pico H / Cortex-M0+ | Pico 2 / Cortex-M33 |
|---|---:|---:|
| UART echo probe, flash payload | 7,576 | 7,384 |
| NetHack size-only ELF, flash payload | 1,545,288 | 1,487,908 |
| Initialized SRAM (`.data`, including RAM-resident code; also stored in flash) | 61,188 | 62,076 |
| Zero-initialized SRAM (`.bss`) | 93,056 | 92,588 |
| Total main SRAM through `__end__`, including RAM vectors and alignment | 154,440 | 154,940 |
| Main SRAM from `__end__` to `__HeapLimit` | 107,704 | 369,348 |
| SDK reserved core-0 stack, separate scratch bank | 2,048 | 2,048 |
| Estimated heap ceiling with an illustrative 16 KiB main-SRAM stack | 91,320 | 352,964 |

Flash payload is the distance from `__flash_binary_start` to `__flash_binary_end`, not the ELF or UF2 file size. The SRAM total excludes the stack and the SDK's link-time minimum heap reservation (the reservation is part of the available heap span, not an additional live allocation). Use the section table and map, not GNU size's one-line `data` column, for initialized SRAM. These builds do not include a filesystem/SD driver or game resources.

The original strict links on **both** targets reported missing platform symbols. The size-only scripts measured a separate link in which those symbols trap; those builds do not produce a NetHack UF2 and were not executed. The ARM compiler's stack-usage files report an `init_dungeons` frame of 5,448/5,456 bytes (Pico H/Pico 2) and a `findtravelpath` frame of 8,504 bytes on both. Those are individual frames, not call-chain peaks. The startup frame alone exceeds even the full 4 KiB scratch bank normally used by core 0. Simply changing boards does not provide the enlarged stack.

**Original estimate, not runtime proof:** The Pico H was estimated to have about 89 KiB left for heap after a 16 KiB stack reservation, before adding filesystem buffers and driver state. Pico 2 leaves about 345 KiB on the same basis; it resolves any heap shortfall that falls within that extra headroom, not a measured ARM allocation failure. The actual Pico H measurements for the later native prototype are above.

The Linux installed data files are about 1.34 MiB excluding executables. Pico H has only about 539 KiB of flash left after the size-only payload, so don't plan on bundling the whole uncompressed data set there. Pico 2 has enough raw flash for a bundle of that approximate size, but neither build includes it and the Linux binary resources are not target fixtures.

## Initial blockers and remaining limits

- **File and directory services.** The original strict ELF link lacked `chdir`, `chmod`, `creat`, `getcwd`, `umask`, `getlogin`, `getpwnam`, `getpwuid`, `getuid`, and `sleep`. Newlib/SDK file stubs did not implement storage. The game prototype adds a bounded file-descriptor table, SD-backed file operations and a single synthetic player identity. It is not a general POSIX filesystem: the playground is isolated, fcntl locking assumes sole access, and Unix ownership/permissions and Windows-side access while the game is running are not supported. SD holds resources, level files and saves. If PSRAM is used later, put it behind explicit offsets and read/write or block-storage calls, e.g. for volatile caching. It is not included in the C address space or in the memory budget.
- **Target data ABI.** The LP64 Linux dungeon, special levels, quest data and saves are not portable. Upstream writers store native widths and structures (including `long` in special level operands and quest offsets); the original probe exposed a host-generated `VERSION_SANITY2` narrowing warning. Use the checked 32-bit generator output and fresh target saves. Save compatibility across platforms or other NetHack builds is not claimed.
- **Runtime services.** The game uses SDK sleep and RNG, a fixed synthetic wall-clock epoch, and a single user. Process creation, shell, job control and mail are out of scope. The build keeps upstream TTY rendering, mirrors it to a small LCD character renderer, swaps POSIX regex for upstream pattern matching, and turns off the external Unix compressor only in a copied build header. The STM32 keyboard firmware itself is unchanged.
- **Beyond the smoke test.** Exercise larger special levels, travel and late-game saves before deciding whether the RP2040 has safe margins across a full run. Heap measurements are samples at input and file I/O, not a complete trace of every allocation. Neither exhaustive save crash-recovery testing nor engine restructuring was undertaken here.

## Reproduce

Dependencies: Bash, curl, tar, coreutils, make, GCC with GNU C17, ncurses development headers/libs and xterm terminfo, bison, flex, gzip, Python 3. For ARM add CMake, Ninja, `arm-none-eabi-gcc`, `arm-none-eabi-g++`, newlib and binutils. The scripts pin source archives by SHA-256; the Linux setup has a fallback when awk is absent. Run from the project root:

```sh
scripts/build-linux.sh
dev/tests/test-linux.py

# Optional Linux-only glibc allocator sampling
gcc -std=gnu17 -O2 -shared -fPIC dev/tests/heap-linux.c -o .build/heap-linux.so
NH_HEAP_PROBE=.build/heap-linux.so dev/tests/test-linux.py

scripts/build-pico.sh pico
scripts/build-pico.sh pico2
```

Each board build leaves `strict-link.log`, `nethack_size_only.elf`, its map file and GCC stack-usage files. To reproduce the size measurements:

```sh
for board in pico pico2; do
    elf=".build/arm-$board/nethack_size_only.elf"
    arm-none-eabi-size -A "$elf"
    arm-none-eabi-nm "$elf" | grep -E '__flash_binary_(start|end)|__end__|__HeapLimit|__Stack(Bottom|Top)'
    find ".build/arm-$board" -name '*.su' -exec cat {} + | sort -k2,2nr | sed -n '1,10p'
done
```

### UART-only hardware smoke test

For repeated flashing of a stock Pico H over Windows, use the separate
[USB-reset bootstrap](#pico-h-two-cable-bootstrap-on-windows) below instead.

Only flash the **serial echo probe**. The SDK is built without TinyUSB; the probe uses Pico UART0 (GP0 TX / GP1 RX) at **115200 baud, 8N1, no flow control**. With the board in BOOTSEL, copy the matching `serial_probe.uf2` to the USB mass-storage volume. Then open the PicoCalc's USB-C serial bridge (typically `/dev/ttyUSB0` on Linux), e.g. `picocom -b 115200 /dev/ttyUSB0`. Press Enter: expect “UART input/output OK. Echoing input:” followed by echoed characters. The [ClockworkPi repository](https://github.com/clockworkpi/PicoCalc) documents the mainboard serial port and schematic. The UF2 files were checked with picotool; flashing and echo were not tested on physical hardware.

To package the echo probes using an installed picotool 2.1.1 (or the local build below):

```sh
picotool uf2 convert .build/arm-pico/serial_probe.elf \
    .build/arm-pico/serial_probe.uf2 --family rp2040
picotool uf2 convert .build/arm-pico2/serial_probe.elf \
    .build/arm-pico2/serial_probe.uf2 --family rp2350-arm-s --abs-block
```

If picotool isn't installed, build the pinned version with the host C++ compiler, then substitute `.build/picotool-host/picotool` in those commands:

```sh
curl -fL https://codeload.github.com/raspberrypi/picotool/tar.gz/refs/tags/2.1.1 -o .build/picotool.tar.gz
printf '%s\n' '19200c6dc4be5acd6fb53de3d7f35c826af596c18879d56f214b795300100260  .build/picotool.tar.gz' | sha256sum -c -
tar -xf .build/picotool.tar.gz -C .build
cmake -S .build/picotool-2.1.1 -B .build/picotool-host -G Ninja \
    -DPICO_SDK_PATH="$PWD/.build/pico-sdk-2.1.1" -DPICOTOOL_NO_LIBUSB=1
cmake --build .build/picotool-host
```

### Pico H two-cable bootstrap on Windows

The image is [pico_h_bootstrap.uf2](../.build/arm-pico-bootstrap/pico_h_bootstrap.uf2).
It is an echo probe, not NetHack or an SD test. It uses native USB for
picotool reset and UART0 for all test traffic. To rebuild it, use
`scripts/build-bootstrap.sh` after fetching the SDK and making a host
picotool available as above. The script fetches the SDK-pinned TinyUSB source.

1. Extract the official [Windows x64 picotool ZIP](https://github.com/raspberrypi/pico-sdk-tools/releases/download/v2.2.0-0/picotool-2.2.0-x64-win.zip)
   and keep its DLLs alongside the executable. In PowerShell from that
   directory, run `.\picotool.exe version`.
2. Leave the Pico H module's micro-USB on Windows. With the PicoCalc off and
   its USB-C unplugged, hold the module's BOOTSEL button while connecting
   micro-USB. Wait for `RPI-RP2`, then release BOOTSEL. Install WinUSB with
   Zadig on **RP2 Boot (Interface 1)** only if not already installed; see
   [picotool's Windows instructions](https://github.com/raspberrypi/picotool#windows).
   Do not replace the mass-storage or USB-to-UART driver.
3. Optionally back up the original flash first with
   `.\picotool.exe save -a -v .\picocalc-stock.uf2`. Keep it separate from the
   test image. Copy **pico_h_bootstrap.uf2** to `RPI-RP2`; the drive ejects
   when the board reboots. Keep a local Windows copy of the bootstrap too.
4. Connect the PicoCalc mainboard USB-C and attach **only its UART bridge**
   to Fedora via usbipd. Unplug and reconnect **only USB-C**, leaving the Pico
   module's micro-USB alone. Compare `usbipd list` in Windows before and after
   to identify the bridge's BUSID. The bootstrap's native USB can also create
   a Windows COM port; leave that device on Windows for picotool. If
   `usbipd` is not installed, install
   [usbipd-win](https://learn.microsoft.com/en-us/windows/wsl/connect-usb) with
   `winget install --exact dorssel.usbipd-win`.
   Run `usbipd bind --busid <BUSID>` once in administrator PowerShell; then,
   with a Fedora WSL shell open, run `usbipd attach --wsl --busid <BUSID>`
   from Windows PowerShell. Use the actual BUSID, not the COM number.
   The Windows COM port can disappear while the bridge is attached to WSL.
   In Fedora, use `lsusb` and `ls -l /dev/ttyUSB*` to find the port. Open it
   at 115200 8N1, no flow control, e.g. `picocom -b 115200 /dev/ttyUSB0`.
   Press Enter and check for
   “UART input/output OK. Echoing input:”, then type a few characters.
   If opening the port gives “Permission denied”, check its owner and group
   with `ls -l /dev/ttyUSB0`. If it is `root:dialout` with group read/write,
   run `sudo usermod -aG dialout "$USER"` and start a shell with the new
   membership (`newgrp dialout`, or a fresh login). Retry picocom without sudo.
5. On Windows, RP2040 does not support a combined forced reset and load.
   In PowerShell, run `.\picotool.exe reboot -f -u` to enter BOOTSEL without
   pressing the button. Wait for Windows to enumerate RP2 Boot (check with
   `.\picotool.exe info` if needed). Then run
   `.\picotool.exe load -v C:\pico-test\pico_h_bootstrap.uf2` (adjust the
   path). After verification succeeds, run `.\picotool.exe reboot` to boot
   from flash. Leave the UART terminal open to see the fresh bootstrap banner.
   If `RPI-RP2` mounts but picotool cannot connect, the mass-storage interface
   still works: copy the UF2 to `RPI-RP2` in Explorer. The Pico programs the
   image and reboots automatically; do not run a separate reboot command.
   Check the fresh UART banner and echo. This is a boot check, not picotool's
   read-back verification. To use `load -v`, install WinUSB on **RP2 Boot
   (Interface 1)** only, leaving the mass-storage interface alone.
   Leave reset support enabled in future test images.
   If firmware stops servicing native USB, physical BOOTSEL remains the
   recovery route.

The two-cable workflow was verified on a physical Pico H: from Fedora,
Windows picotool requested BOOTSEL over native USB, PowerShell copied the
bootstrap UF2 to the mounted `RPI-RP2` volume, and Fedora received the fresh
boot banner and verified UART echo on the separate USB-C bridge. No button
press or Explorer interaction was needed. This verified boot and echo, not
picotool flash read-back or SD access.
