#!/usr/bin/env python3
"""Generate the SDK linker map with a larger core-0 stack."""
import argparse
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
loader = parser.add_mutually_exclusive_group()
loader.add_argument("--uf2-loader", action="store_true", help="reserve the top 16 KiB of stock Pico flash")
loader.add_argument("--uf2-loader-pico2", action="store_true", help="fit pelrun v2.4.1 Pico 2 App partition")
args = parser.parse_args()
script = args.source.read_text()
changes = {
    "__HeapLimit = ORIGIN(RAM) + LENGTH(RAM);":
        "__HeapLimit = ORIGIN(RAM) + LENGTH(RAM) - SIZEOF(.stack_dummy);",
    ".stack_dummy (NOLOAD):": ".stack_dummy __HeapLimit (NOLOAD):",
    "KEEP(*(.stack*))\n    } > SCRATCH_Y": "KEEP(*(.stack*))\n    } > RAM",
    "__StackLimit = ORIGIN(RAM) + LENGTH(RAM);": "__StackLimit = __HeapLimit;",
    "__StackTop = ORIGIN(SCRATCH_Y) + LENGTH(SCRATCH_Y);":
        "__StackTop = ORIGIN(RAM) + LENGTH(RAM);",
    'ASSERT(__StackLimit >= __HeapLimit, "region RAM overflowed")':
        '''ASSERT(SIZEOF(.stack_dummy) == 16k, "expected 16 KiB stack")
    ASSERT(ADDR(.heap) + SIZEOF(.heap) <= __HeapLimit, "heap overlaps core 0 stack")''',
}
if args.uf2_loader:
    # The RP2040 loader leaves the application's XIP origin unchanged.
    # Its reserved top-of-flash region is outside this application's span.
    changes['INCLUDE "pico_flash_region.ld"'] = (
        "FLASH(rx) : ORIGIN = 0x10000000, LENGTH = 2048k - 16k")

if args.uf2_loader_pico2:
    # Both direct boot and the partitioned app use the same logical XIP
    # origin. The loader/ROM maps that origin to physical offset 8 KiB.
    changes['INCLUDE "pico_flash_region.ld"'] = (
        "FLASH(rx) : ORIGIN = 0x10000000, LENGTH = 4096k - 8k")

for old, new in changes.items():
    if script.count(old) != 1:
        raise SystemExit(f"Unsupported SDK linker script: {old!r}")
    script = script.replace(old, new)
args.output.write_text(script)
