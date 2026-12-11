"""Windows BOOTSEL copy and raw Fedora UART helpers for the PicoCalc."""
from contextlib import contextmanager
import os
import termios
import tty

from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from flash_pico import flash

@contextmanager
def uart(port):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY)
    original = termios.tcgetattr(fd)
    try:
        tty.setraw(fd)
        settings = termios.tcgetattr(fd)
        settings[4] = settings[5] = termios.B115200
        settings[2] &= ~termios.CRTSCTS
        termios.tcsetattr(fd, termios.TCSANOW, settings)
        yield fd
    finally:
        termios.tcsetattr(fd, termios.TCSANOW, original)
        os.close(fd)


def send(fd, data):
    pending = memoryview(data)
    while pending:
        pending = pending[os.write(fd, pending):]
