#!/usr/bin/env python3
"""Copy a verified PicoCalc application to the selected Windows BOOTSEL drive."""
import argparse
import base64
from pathlib import Path
import subprocess

from pico_uf2 import validate_uf2

POWERSHELL = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"
PICOTOOL = Path("/mnt/c/Users/victo/Documents/picotool-2.2.0-x64-win/picotool/picotool.exe")
BOOTSEL = {"pico": ("RPI-RP2", "RP2040|RPI-RP2"), "pico2": ("RP2350", "RP2350")}


def windows_path(path):
    return subprocess.check_output(["wslpath", "-w", Path(path).resolve(strict=True)],
                                   text=True).strip()


def ps_quote(value):
    return "'" + value.replace("'", "''") + "'"


def flash(picotool, image, board="pico"):
    image = Path(image)
    validate_uf2(image.read_bytes(), board)
    label, identity = BOOTSEL[board]
    script = r"""
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
function Find-Bootsel {
    $volumes = @(Get-Volume -FileSystemLabel $label -ErrorAction SilentlyContinue)
    if ($volumes.Count -gt 1) { throw "More than one $label volume is mounted" }
    $volumes
}
try {
    $volume = Find-Bootsel
    if (-not $volume) {
        Push-Location (Split-Path -Parent $tool)
        try {
            & $tool reboot -f -u
            if ($LASTEXITCODE -ne 0) {
                throw "picotool reboot failed; try holding BOOTSEL while connecting the module"
            }
        } finally { Pop-Location }
    }
    $deadline = (Get-Date).AddSeconds(15)
    do {
        $volume = Find-Bootsel
        if ($volume -and $volume.DriveLetter) {
            $dest = $volume.DriveLetter + ':\'
            $info = Join-Path $dest 'INFO_UF2.TXT'
            if (Test-Path -LiteralPath $info) {
                if ((Get-Content -Raw -LiteralPath $info) -notmatch $identity) {
                    throw "Unexpected BOOTSEL identity on $dest"
                }
                Copy-Item -LiteralPath $image -Destination $dest
                Write-Output "Copied verified UF2 to $label ($dest)"
                exit 0
            }
        }
        Start-Sleep -Milliseconds 250
    } while ((Get-Date) -lt $deadline)
    throw "$label BOOTSEL volume did not appear"
} catch {
    [Console]::Error.WriteLine($_)
    exit 1
}
"""
    variables = {
        "label": label, "identity": identity, "image": windows_path(image),
        # Do not require picotool to exist if the board is already in BOOTSEL.
        "tool": subprocess.check_output(["wslpath", "-w", Path(picotool or PICOTOOL).absolute()],
                                        text=True).strip(),
    }
    prefix = "".join(f"${name} = {ps_quote(value)}\n" for name, value in variables.items())
    encoded = base64.b64encode((prefix + script).encode("utf-16le")).decode()
    subprocess.run([POWERSHELL, "-NoProfile", "-NonInteractive", "-EncodedCommand", encoded],
                   check=True, timeout=40)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     epilog="On Pico/Pico H use direct flashing only when no SD loader is installed.")
    parser.add_argument("board", choices=BOOTSEL)
    parser.add_argument("--picotool", type=Path)
    parser.add_argument("--image", type=Path)
    args = parser.parse_args()
    image = args.image or Path(f".build/arm-{args.board}-game/nethack-{args.board}.uf2")
    flash(args.picotool, image, args.board)


if __name__ == "__main__":
    main()
