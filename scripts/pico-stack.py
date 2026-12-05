#!/usr/bin/env python3
"""Reserve the top 16 KiB of RP2040 main RAM for core 0, below scratch X."""
import sys
from pathlib import Path

source, output = map(Path, sys.argv[1:])
script = source.read_text()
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
for old, new in changes.items():
    if script.count(old) != 1:
        raise SystemExit(f"Unsupported SDK linker script: {old!r}")
    script = script.replace(old, new)
output.write_text(script)
