"""Windows BOOTSEL copy and raw Fedora UART helpers for the PicoCalc."""
import base64
from contextlib import contextmanager
import os
import subprocess
import termios
import tty

POWERSHELL = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"


def flash(picotool, windows_image):
    subprocess.run([picotool, "reboot", "-f", "-u"], check=True, timeout=20)
    script = r"""
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$deadline = (Get-Date).AddSeconds(15)
do {
    $volumes = @(Get-Volume -FileSystemLabel RPI-RP2 -ErrorAction SilentlyContinue |
        Where-Object DriveLetter)
    if ($volumes.Count -gt 1) { throw 'More than one RPI-RP2 drive is mounted' }
    if ($volumes.Count -eq 1) {
        $dest = $volumes[0].DriveLetter + ':\'
        $info = Join-Path $dest 'INFO_UF2.TXT'
        if (Test-Path -LiteralPath $info) { break }
    }
    $dest = $null
    Start-Sleep -Milliseconds 250
} while ((Get-Date) -lt $deadline)
if (-not $dest) { throw 'RPI-RP2 boot volume did not appear' }
if ((Get-Content -Raw -LiteralPath $info) -notmatch 'RP2040|RPI-RP2') {
    throw 'Unexpected BOOTSEL device'
}
Copy-Item -LiteralPath IMAGE -Destination $dest
"""
    script = script.replace("IMAGE", "'" + windows_image.replace("'", "''") + "'")
    encoded = base64.b64encode(script.encode("utf-16le")).decode()
    subprocess.run([POWERSHELL, "-NoProfile", "-NonInteractive", "-EncodedCommand", encoded],
                   check=True, timeout=35)


def windows_path(image):
    return subprocess.check_output(["wslpath", "-w", image.resolve(strict=True)],
                                   text=True).strip()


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
