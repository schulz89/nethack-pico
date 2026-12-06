"""Check that a stock Pico H application UF2 stays below pelrun UF2 Loader."""
import argparse
from pathlib import Path
import struct

FLASH_START = 0x10000000
LOADER_START = FLASH_START + 2 * 1024 * 1024 - 16 * 1024
RP2040_FAMILY = 0xE48BFF56
BLOCK_SIZE = 512
PAGE_SIZE = 256


def validate_uf2(data: bytes) -> int:
    """Return bytes spanned by the image, or raise ValueError on invalid blocks."""
    if not data or len(data) % BLOCK_SIZE:
        raise ValueError("expected nonempty 512-byte UF2 blocks")

    total = len(data) // BLOCK_SIZE
    pages = set()
    numbers = set()
    for offset in range(0, len(data), BLOCK_SIZE):
        magic1, magic2, flags, address, size, number, count, family = struct.unpack_from(
            "<8I", data, offset
        )
        (end_magic,) = struct.unpack_from("<I", data, offset + BLOCK_SIZE - 4)
        if (magic1, magic2, end_magic) != (0x0A324655, 0x9E5D5157, 0x0AB16F30):
            raise ValueError(f"invalid UF2 magic in block {offset // BLOCK_SIZE}")
        if flags != 0x2000 or family != RP2040_FAMILY:
            raise ValueError("expected an RP2040 flash-only UF2")
        if count != total or number >= total or number in numbers:
            raise ValueError("invalid UF2 block count or number")
        if size != PAGE_SIZE or address % PAGE_SIZE:
            raise ValueError(f"invalid flash page at {address:#010x}")
        if not FLASH_START <= address or address + size > LOADER_START:
            raise ValueError(f"flash page at {address:#010x} is outside the loader-safe range")
        if address in pages:
            raise ValueError(f"duplicate flash page at {address:#010x}")
        pages.add(address)
        numbers.add(number)
    if FLASH_START not in pages:
        raise ValueError("missing boot page at 0x10000000")
    return max(pages) + PAGE_SIZE - FLASH_START


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("uf2", type=Path)
    args = parser.parse_args()
    try:
        size = validate_uf2(args.uf2.read_bytes())
    except ValueError as error:
        parser.exit(1, f"{args.uf2}: {error}\n")
    print(f"RP2040 UF2 Loader flash range OK: {size:,} bytes; "
          f"{LOADER_START - FLASH_START - size:,} bytes before reserved flash")


if __name__ == "__main__":
    main()
