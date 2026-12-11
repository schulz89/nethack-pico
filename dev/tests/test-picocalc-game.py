#!/usr/bin/env python3
"""Stage an isolated SD playground and run the depth-2 save/restore smoke test."""
import argparse
import os
from pathlib import Path
import re
import secrets
import select
import termios
import time

from picocalc_uart import flash, send, uart

BOOT = {"pico": rb"Pico H", "pico2": rb"Pico 2"}
# The staged release also contains optional help, tribute, and later levels.
EARLY_GAME = ("sysconf", "perm", "record", "logfile", "xlogfile", "symbols",
              "dungeon", "quest.dat", "rumors", "oracles", "engrave", "epitaph",
              "bogusmon", "data")


class Console:
    def __init__(self, fd, capture):
        self.fd = fd
        self.capture = capture
        self.buffer = bytearray()

    def expect(self, pattern, more=False, timeout=15):
        if more:
            pattern = rb"(?P<requested>" + pattern + rb")|(?P<more>--More--)"
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if b"NH EXIT 1 " in self.buffer:
                raise RuntimeError(f"NetHack exited with an error: {bytes(self.buffer[-900:])!r}")
            match = re.search(pattern, self.buffer)
            if match:
                message = match[0]
                is_more = more and match["more"]
                del self.buffer[:match.end()]
                if is_more:
                    self.send(b" ")
                    continue
                return message
            if select.select([self.fd], [], [], 0.2)[0]:
                chunk = os.read(self.fd, 4096)
                self.capture.write(chunk)
                self.buffer.extend(chunk)
        raise RuntimeError(f"Missing {pattern!r}, UART tail: {bytes(self.buffer[-1600:])!r}")

    def send(self, data):
        send(self.fd, data)

    def dismiss_pages(self):
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            page = self.buffer.find(b"--More--")
            if page >= 0:
                del self.buffer[:page + len(b"--More--")]
                self.send(b" ")
                continue
            if not select.select([self.fd], [], [], 0.6)[0]:
                return
            chunk = os.read(self.fd, 4096)
            self.capture.write(chunk)
            self.buffer.extend(chunk)
        raise RuntimeError("Messages did not settle")

    def reset(self, args, first=False):
        termios.tcflush(self.fd, termios.TCIFLUSH)
        self.buffer.clear()
        if not args.serial_only:
            flash(args.picotool, args.image, args.board)
        elif first:
            # The SD loader has already started the game picker.
            self.send(b"panel\n")
            self.expect(rb"PANEL spans=")
            return
        else:
            self.send(b"\n")
        self.expect(BOOT[args.board] + rb" NetHack SD console ready\r?\n")

    def upload(self, path):
        data = path.read_bytes()
        self.send(f"put {path.name} {len(data)}\n".encode())
        checksum = 2166136261
        for offset in range(0, len(data), 1024):
            self.expect(rb"SEND\r?\n")
            block = data[offset:offset + 1024]
            self.send(block)
            for byte in block:
                checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
        self.expect(f"STORED {checksum:08x}".encode() + rb"\r?\n")
        print(f"Staged {path.name}: {len(data)} bytes, checksum {checksum:08x}", flush=True)

    def save(self):
        self.send(b"S")
        self.expect(rb"Really save", more=True)
        self.send(b"y")
        result = self.expect(rb"NH EXIT [^\r\n]+\r?\n", more=True)
        print(result.decode().strip(), flush=True)
        if not result.startswith(b"NH EXIT 0 "):
            raise RuntimeError("NetHack did not exit successfully")
        panel = self.expect(rb"PANEL spans=[^\r\n]+\r?\n")
        print(panel.decode().strip(), flush=True)
        spans = int(re.search(rb"spans=(\d+)", panel)[1])
        if spans <= 52:
            raise RuntimeError("LCD did not receive game redraws beyond the launcher")

    def launch(self, playground, local_layout):
        command = f"local {playground}\n" if local_layout else "play\n"
        self.send(command.encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--picotool", type=Path)
    parser.add_argument("--board", choices=BOOT, default="pico")
    parser.add_argument("--serial-only", action="store_true",
                        help="start from an already loaded picker and reboot via UART after saving")
    parser.add_argument("--port", default="/dev/ttyUSB0")
    parser.add_argument("--image", type=Path)
    parser.add_argument("--data", type=Path, default=Path(".build/pico-data"))
    parser.add_argument("--all-assets", action="store_true", help="stage all installed data, not just the opening fixture")
    parser.add_argument("--oracle", action="store_true", help="test loading the Oracle after restoring")
    parser.add_argument("--throw-check", action="store_true",
                        help="after reaching the Oracle, throw a dagger left and check for leaked padding")
    parser.add_argument("--local-layout", action="store_true",
                        help="play with the LCD layout while controlling the test over UART")
    parser.add_argument("--color-check", action="store_true",
                        help="require real ANSI foreground colors in the local game output")
    parser.add_argument("--reuse", help="use an already staged playground ID without uploading")
    parser.add_argument("--discard-interrupted", action="store_true",
                        help="allow clearing a failed test game in the selected playground")
    args = parser.parse_args()
    if args.image is None:
        args.image = Path(f".build/arm-{args.board}-game/nethack-{args.board}.uf2")
    if args.throw_check and not args.oracle:
        parser.error("--throw-check requires --oracle")
    if args.color_check and not args.local_layout:
        parser.error("--color-check requires --local-layout")
    data = [args.data / name for name in EARLY_GAME]
    if args.oracle and not args.all_assets:
        data.append(args.data / "oracle.lev")
    if args.all_assets:
        data.extend(path for path in sorted(args.data.iterdir())
                    if path.is_file() and path.name not in EARLY_GAME
                    and path.name != "date.h" and not path.name.startswith("data-abi-"))
    for path in data:
        if not path.is_file():
            raise FileNotFoundError(path)
    playground = args.reuse or secrets.token_hex(4).upper()
    if not re.fullmatch(r"[0-9A-F]{8}", playground):
        parser.error("playground ID must be eight uppercase hex digits")
    print(f"Playground: SD:/NHPROBE/{playground}", flush=True)
    capture_path = Path(".build") / f"pico-game-{playground}.tty"
    print(f"UART capture: {capture_path}", flush=True)

    with uart(args.port) as fd, capture_path.open("ab", buffering=0) as capture:
        capture_start = capture.tell()
        console = Console(fd, capture)
        console.reset(args, first=True)
        console.send(f"root {playground}\n".encode())
        console.expect(rb"ROOT OK\r?\n")
        if not args.reuse:
            for path in data:
                console.upload(path)
        console.launch(playground, args.local_layout)
        first = console.expect(rb"Dlvl:1|Destroy[^?]*game\?", more=True)
        if first != b"Dlvl:1":
            if not (args.reuse and args.discard_interrupted):
                raise RuntimeError("An existing game locked this playground")
            console.send(b"y")
            console.expect(rb"Dlvl:1", more=True)
        print("New game at depth 1.", flush=True)
        console.dismiss_pages()
        console.send(b"\x06\x14")
        console.expect(rb"want to be teleported", more=True)
        console.dismiss_pages()
        console.send(b">.>")
        console.expect(rb"You descend the stairs", more=True)
        console.expect(rb"Dlvl:2", more=True)
        print("Descended the stairs to depth 2.", flush=True)
        console.save()
        local_end = capture.tell()

        console.reset(args)
        console.send(f"root {playground}\n".encode())
        console.expect(rb"ROOT OK\r?\n")
        # Cross the modes in the local test to check shared save compatibility.
        console.launch(playground, False)
        console.expect(rb"Restoring save file", more=True)
        console.expect(rb"keep the save file", more=True)
        console.send(b"n")
        console.expect(rb"Dlvl:2", more=True)
        print("Restored from SD at depth 2.", flush=True)
        if args.oracle:
            console.send(b"\x16")
            console.expect(rb"To what level do you want to teleport", more=True)
            console.send(b"oracle\n")
            depth = console.expect(rb"Dlvl:[5-9](?= )", more=True)
            print(f"Loaded the Oracle at {depth.decode()}.", flush=True)
        if args.throw_check:
            console.dismiss_pages()
            console.send(b"\x17")  # wizard wish
            console.expect(rb"what do you wish", more=True)
            console.send(b"an uncursed dagger\n")
            item = console.expect(rb"[a-zA-Z] - [^\x1b\r\n]*dagger", more=True)
            console.dismiss_pages()
            console.send(b"t")
            console.expect(rb"What do you want to throw", more=True)
            console.send(item[:1])
            console.expect(rb"[Ii]n what direction", more=True)
            console.send(b"h")
            console.dismiss_pages()
        console.save()
    with capture_path.open("rb") as capture:
        capture.seek(capture_start)
        output = capture.read()
        if re.search(rb"making a maze|program in disorder|incompatible version", output, re.IGNORECASE):
            raise RuntimeError("Game reported a resource or runtime error; see UART capture")
        if args.throw_check:
            if b"$<50>" in output:
                raise RuntimeError("Literal terminal padding leaked into projectile output")
            print("PASS: no terminal padding leaked during the throw.")
        if args.color_check:
            colors = set(re.findall(rb"\x1b\[(3[0-7])m", output[:local_end - capture_start]))
            if len(colors) < 2:
                raise RuntimeError(f"Expected multiple real ANSI game colors, got {colors}")
            print(f"PASS: local game emitted ANSI foreground codes {', '.join(c.decode() for c in sorted(colors))}.")
    print("PASS: native game, stairs, save, hardware reset, restore at depth 2.")


if __name__ == "__main__":
    main()
