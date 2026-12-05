#!/usr/bin/env python3
"""Flash the SD probe twice and verify a fresh test file survives the reset."""
import argparse
import os
from pathlib import Path
import re
import secrets
import select
import termios
import time

from picocalc_uart import flash, send, uart, windows_path

BOOT_BANNER = b"Pico H SD/memory probe ready"


def read_until(fd, pattern, timeout=15):
    data = bytearray()
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if select.select([fd], [], [], 0.25)[0]:
            data.extend(os.read(fd, 4096))
            match = re.search(pattern, data, re.MULTILINE)
            if match:
                print(data.decode(errors="replace").strip(), flush=True)
                return bytes(data)
    raise RuntimeError(f"UART timed out waiting for {pattern!r}; received {bytes(data)!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--picotool", required=True, help="WSL path to Windows picotool.exe")
    parser.add_argument("--port", default="/dev/ttyUSB0")
    parser.add_argument("--image", type=Path,
                        default=Path(".build/arm-pico-bootstrap/pico_h_sd_probe.uf2"))
    args = parser.parse_args()

    windows_image = windows_path(args.image)
    test_id = secrets.token_hex(4).upper()
    print(f"SD test file: {test_id}.NHP (created only if absent)", flush=True)

    with uart(args.port) as fd:
        checksums = []
        for action in ("w", "r"):
            termios.tcflush(fd, termios.TCIFLUSH)
            flash(args.picotool, windows_image)
            read_until(fd, BOOT_BANNER + rb"\r?\n")
            send(fd, f"{action} {test_id}\r".encode())
            output = read_until(fd, rb"^(?:PASS|FAIL[^\r\n]*)\r?\n")
            checksum = re.search(rb"checksum=([0-9a-f]{8})", output)
            if not checksum or not re.search(rb"^PASS\r?\n", output, re.MULTILINE):
                raise RuntimeError(f"SD probe failed at {action!r}")
            checksums.append(checksum[1])
        if checksums[0] != checksums[1]:
            raise RuntimeError(f"Checksum mismatch: {checksums}")
        print(f"PASS: {test_id}.NHP survived reload; checksum {checksums[0].decode()}")


if __name__ == "__main__":
    main()
