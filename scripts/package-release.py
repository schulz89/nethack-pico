#!/usr/bin/env python3
"""Package the built firmware, its matching SD files, and corresponding sources."""
import hashlib
from pathlib import Path
import tarfile
import zipfile

from pico_uf2 import validate_uf2


def main():
    root = Path(__file__).resolve().parents[1]
    build = root / ".build"
    releases = build / "release"
    releases.mkdir(exist_ok=True)
    stem = "nethack-picocalc-beta"
    binary = releases / f"{stem}.zip"
    sources = releases / f"{stem}-source.tar.gz"
    original_assets = build / "linux/games/lib/nethackdir"
    target_assets = build / "pico-data"
    firmware = {board: build / f"arm-{board}-game/nethack-{board}.uf2"
                for board in ("pico", "pico2")}
    for board, image in firmware.items():
        validate_uf2(image.read_bytes(), board)
    # The picker recognizes this as the main game. SD layout stays compatible
    # with the provisioner, but users never need to type the directory ID.
    playground = "sd-card/NHPROBE/4E484143"
    state_files = {"perm", "record", "logfile", "xlogfile"}
    assets = sorted(path.name for path in original_assets.iterdir() if path.is_file()
                    and path.name not in {"nethack", "recover"})
    assert {"dungeon", "quest.dat", "sysconf", "oracle.lev"} <= set(assets)
    dependencies = {
        "Pico-SDK.txt": build / "pico-sdk-2.1.1/LICENSE.TXT",
        "TinyUSB.txt": build / "tinyusb-86ad6e56c1700e85f1c5678607a762cfe3aa2f47/LICENSE",
        "FatFs-SPI.txt": build / "no-OS-FatFS-SD-SPI-RPi-Pico-196016f525e5b9c161f2b965ddd3045a4ef87649/LICENSE",
        "FatFs.txt": build / "no-OS-FatFS-SD-SPI-RPi-Pico-196016f525e5b9c161f2b965ddd3045a4ef87649/FatFs_SPI/ff15/LICENSE.txt",
    }
    project_files = (".gitignore", "README.md", "LICENSE", "THIRD_PARTY.md",
                     "licenses", "pico", "scripts", "dev")
    archives = ("nethack.tar.gz", "pico-sdk.tar.gz", "tinyusb.tar.gz",
                "fatfs-spi.tar.gz", "picotool.tar.gz")

    with zipfile.ZipFile(binary.with_suffix(".zip.tmp"), "w", zipfile.ZIP_DEFLATED) as out:
        for name in ("README.md", "LICENSE", "THIRD_PARTY.md"):
            out.write(root / name, name)
        for path in sorted((root / "licenses").iterdir()):
            out.write(path, f"licenses/{path.name}")
        for name, path in dependencies.items():
            out.write(path, f"licenses/{name}")
        printf_path = build / "pico-sdk-2.1.1/src/rp2_common/pico_printf/printf.c"
        printf_notice = printf_path.read_text().split("#include", 1)[0]
        out.writestr("licenses/Pico-printf.txt", printf_notice)
        for image in firmware.values():
            out.write(image, image.name)
        out.write(firmware["pico"], "nethack-picocalc.uf2")  # legacy Pico H name
        for name in assets:
            if name in state_files:
                out.writestr(f"{playground}/{name}", b"")
            else:
                out.write(target_assets / name, f"{playground}/{name}")
        out.writestr(f"{playground}/save/", "")
        out.writestr("SOURCE.txt",
                     f"Corresponding source: {sources.name}, distributed alongside this ZIP.\n"
                     "See README.md for build instructions and THIRD_PARTY.md for upstream sources.\n")

    def source_members(info):
        # Build caches and editor/bytecode files are not source deliverables.
        if any(part in {"__pycache__", ".build", ".git", ".vscode"} for part in Path(info.name).parts):
            return None
        return info

    with tarfile.open(sources.with_suffix(".gz.tmp"), "w:gz") as out:
        for name in project_files:
            out.add(root / name, arcname=f"{stem}/{name}", filter=source_members)
        for name in archives:
            out.add(build / name, arcname=f"{stem}/.build/{name}")

    binary.with_suffix(".zip.tmp").replace(binary)
    sources.with_suffix(".gz.tmp").replace(sources)
    checksums = releases / "SHA256SUMS"
    checksums.write_text("".join(
        f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n"
        for path in (binary, sources)))
    print(f"Release: {binary}\nSource:  {sources}\nSHA-256: {checksums}")


if __name__ == "__main__":
    main()
