"""Check stock Pico/Pico 2 UF2 families and pelrun v2.4.1 application bounds."""
import argparse
from pathlib import Path
import struct

FLASH_START = 0x10000000
LOADER_START = FLASH_START + 2 * 1024 * 1024 - 16 * 1024
RP2040_FAMILY = 0xE48BFF56
RP2350_ARM_FAMILY = 0xE48BFF59
# v2.4.1 maps physical [0x2000, 0x400000) to logical XIP at FLASH_START.
FLASH_LIMITS = {"pico": LOADER_START, "pico2": FLASH_START + 0x3FE000}
FAMILIES = {"pico": RP2040_FAMILY, "pico2": RP2350_ARM_FAMILY}
BLOCK_SIZE = 512
PAGE_SIZE = 256


def validate_uf2(data: bytes, board: str = "pico") -> int:
    """Return bytes spanned by the image, or raise ValueError on invalid blocks."""
    if not data or len(data) % BLOCK_SIZE:
        raise ValueError("expected nonempty 512-byte UF2 blocks")

    total = len(data) // BLOCK_SIZE
    # picotool emits the E10 workaround as a separate leading block, not
    # part of the app block count. Accept only the exact ignore marker.
    if board == "pico2" and struct.unpack_from("<I", data, 28)[0] == 0xE48BFF57:
        marker = struct.pack("<8I", 0x0A324655, 0x9E5D5157, 0xA000,
                             0x10FFFF00, PAGE_SIZE, 0, 2, 0xE48BFF57)
        marker += bytes([0xEF]) * PAGE_SIZE + struct.pack("<I", 0x9957E304)
        marker = marker.ljust(508, b"\0") + struct.pack("<I", 0x0AB16F30)
        if data[:BLOCK_SIZE] != marker:
            raise ValueError("invalid RP2350-E10 ignore block")
        data = data[BLOCK_SIZE:]
        total -= 1

    pages = set()
    numbers = set()
    for offset in range(0, len(data), BLOCK_SIZE):
        magic1, magic2, flags, address, size, number, count, family = struct.unpack_from(
            "<8I", data, offset
        )
        (end_magic,) = struct.unpack_from("<I", data, offset + BLOCK_SIZE - 4)
        if (magic1, magic2, end_magic) != (0x0A324655, 0x9E5D5157, 0x0AB16F30):
            raise ValueError(f"invalid UF2 magic in block {offset // BLOCK_SIZE}")
        if flags != 0x2000 or family != FAMILIES[board]:
            raise ValueError(f"expected a {'RP2040' if board == 'pico' else 'RP2350 Arm Secure'} flash-only UF2")
        if count != total or number >= total or number in numbers:
            raise ValueError("invalid UF2 block count or number")
        if size != PAGE_SIZE or address % PAGE_SIZE:
            raise ValueError(f"invalid flash page at {address:#010x}")
        if not FLASH_START <= address or address + size > FLASH_LIMITS[board]:
            raise ValueError(f"flash page at {address:#010x} is outside the loader-safe range")
        if address in pages:
            raise ValueError(f"duplicate flash page at {address:#010x}")
        pages.add(address)
        numbers.add(number)
    if FLASH_START not in pages:
        raise ValueError("missing boot page at 0x10000000")
    if board == "pico2" and len(pages) * PAGE_SIZE != max(pages) + PAGE_SIZE - FLASH_START:
        raise ValueError("expected contiguous RP2350 application pages")
    return max(pages) + PAGE_SIZE - FLASH_START


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("uf2", type=Path)
    parser.add_argument("--board", choices=FAMILIES, default="pico")
    args = parser.parse_args()
    try:
        size = validate_uf2(args.uf2.read_bytes(), args.board)
    except ValueError as error:
        parser.exit(1, f"{args.uf2}: {error}\n")
    print(f"{args.board} UF2 Loader flash range OK: {size:,} bytes; "
          f"{FLASH_LIMITS[args.board] - FLASH_START - size:,} bytes before reserved flash")


if __name__ == "__main__":
    main()
