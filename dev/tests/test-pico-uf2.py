"""Run with PYTHONPATH=scripts python3 dev/tests/test-pico-uf2.py."""
import struct
import unittest

from pico_uf2 import (FLASH_LIMITS, FLASH_START, LOADER_START, RP2040_FAMILY,
                      RP2350_ARM_FAMILY, validate_uf2)


def page(address, number, total, family=RP2040_FAMILY):
    block = bytearray(512)
    struct.pack_into("<8I", block, 0, 0x0A324655, 0x9E5D5157, 0x2000,
                     address, 256, number, total, family)
    struct.pack_into("<I", block, 508, 0x0AB16F30)
    return block


class StockPicoUF2Test(unittest.TestCase):
    def test_page_immediately_below_loader_is_allowed(self):
        image = page(FLASH_START, 0, 2) + page(LOADER_START - 256, 1, 2)
        self.assertEqual(validate_uf2(image), LOADER_START - FLASH_START)

    def test_page_at_loader_start_is_refused(self):
        image = page(FLASH_START, 0, 2) + page(LOADER_START, 1, 2)
        with self.assertRaisesRegex(ValueError, "loader-safe"):
            validate_uf2(image)

    def test_wrong_chip_family_is_refused(self):
        with self.assertRaisesRegex(ValueError, "RP2040"):
            validate_uf2(page(FLASH_START, 0, 1, family=0xE48BFF59))

    def test_missing_boot_page_is_refused(self):
        with self.assertRaisesRegex(ValueError, "boot page"):
            validate_uf2(page(FLASH_START + 256, 0, 1))


class Pico2UF2Test(unittest.TestCase):
    def test_relative_app_image_with_ignore_block(self):
        marker = page(0x10FFFF00, 0, 2, 0xE48BFF57)
        struct.pack_into("<I", marker, 8, 0xA000)
        marker[32:288] = bytes([0xEF]) * 256
        struct.pack_into("<I", marker, 288, 0x9957E304)
        image = page(FLASH_START, 0, 1, RP2350_ARM_FAMILY)
        self.assertEqual(validate_uf2(marker + image, "pico2"), 256)
        marker[32] = 0
        with self.assertRaisesRegex(ValueError, "ignore block"):
            validate_uf2(marker + image, "pico2")

    def test_partition_end_is_refused(self):
        image = (page(FLASH_START, 0, 2, RP2350_ARM_FAMILY)
                 + page(FLASH_LIMITS["pico2"], 1, 2, RP2350_ARM_FAMILY))
        with self.assertRaisesRegex(ValueError, "loader-safe"):
            validate_uf2(image, "pico2")

    def test_rp2040_image_is_refused(self):
        with self.assertRaisesRegex(ValueError, "RP2350"):
            validate_uf2(page(FLASH_START, 0, 1), "pico2")


if __name__ == "__main__":
    unittest.main()
