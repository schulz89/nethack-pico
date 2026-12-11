#!/usr/bin/env python3
"""Run a new game and restore it through a real PTY; keep the tty captures."""
import errno
import os
from pathlib import Path
import pty
import re
import select
import shutil
import tempfile
import time

root = Path(__file__).resolve().parents[2]
installed = root / ".build/linux/games/lib/nethackdir"
run = Path(tempfile.mkdtemp(prefix="smoke-", dir=root / ".build"))
play = run / "play"
shutil.copytree(installed, play)


class Game:
    def __init__(self, label):
        self.log = run / f"{label}.tty"
        self.data = bytearray()
        self.mark = 0
        self.eof = False
        self.waited = False
        self.pid, self.fd = pty.fork()
        if not self.pid:
            env = dict(os.environ, TERM="xterm", LINES="24", COLUMNS="80",
                       LC_ALL="C", HOME=str(run), NETHACKDIR=str(play),
                       NETHACKOPTIONS="!color,!autopickup,!legacy,gender:female,align:lawful")
            if preload := env.pop("NH_HEAP_PROBE", None):
                env["LD_PRELOAD"] = str(Path(preload).resolve())
            os.chdir(play)
            os.execve("./nethack", ["nethack", "-D", "-uProbe", "-pValkyrie", "-rhuman"], env)
        print(f"{label}: {self.log}", flush=True)

    def read(self, timeout):
        if self.eof or not select.select([self.fd], [], [], timeout)[0]:
            return False
        try:
            chunk = os.read(self.fd, 65536)
        except OSError as exc:
            if exc.errno != errno.EIO:
                raise
            chunk = b""
        self.eof = not chunk
        self.data.extend(chunk)
        return bool(chunk)

    def expect(self, pattern):
        deadline = time.monotonic() + 12
        while True:
            match = re.search(rb"(" + pattern + rb")|(--More--)", self.data[self.mark:])
            if match:
                self.mark += match.end()
                if match.group(2):
                    self.send(b" ")
                    continue
                return
            if self.eof or time.monotonic() >= deadline:
                raise AssertionError(f"Missing {pattern!r}; see {self.log}")
            self.read(0.1)

    def dismiss_pages(self):
        # The depth status can appear before startup messages (e.g. a moon
        # notice). Do not let a --More-- prompt consume a gameplay command.
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            page = self.data.find(b"--More--", self.mark)
            if page >= 0:
                self.mark = page + len(b"--More--")
                self.send(b" ")
            elif not self.read(0.5):
                return
        raise AssertionError(f"Messages did not settle; see {self.log}")

    def send(self, data):
        os.write(self.fd, data)

    def measure(self, label):
        status = Path(f"/proc/{self.pid}/status").read_text()
        fields = [line.strip() for line in status.splitlines()
                  if line.startswith(("VmRSS:", "VmHWM:", "VmData:", "VmStk:"))]
        print(f"{label}: {'; '.join(fields)}")

    def finish(self):
        deadline = time.monotonic() + 12
        while not self.eof and time.monotonic() < deadline:
            self.read(0.1)
        if not self.eof:
            raise AssertionError(f"Game did not exit; see {self.log}")
        _, status = os.waitpid(self.pid, 0)
        self.waited = True
        assert os.waitstatus_to_exitcode(status) == 0, status
        heap_report = rb"NH_HEAP pid=" + str(self.pid).encode() + rb" [^\r\n]*"
        for line in re.findall(heap_report, self.data):
            print(line.decode())

    def __enter__(self):
        return self

    def __exit__(self, *unused):
        self.log.write_bytes(self.data)
        os.close(self.fd)
        if not self.waited:
            os.kill(self.pid, 9)
            os.waitpid(self.pid, 0)


def save(game):
    game.dismiss_pages()
    game.send(b"S")
    game.expect(rb"Really save")
    game.send(b"y")
    game.finish()


with Game("new") as game:
    game.expect(rb"Dlvl:1")
    game.measure("new game")
    game.dismiss_pages()
    game.send(b"\x06\x14")  # wizard map and controlled same-level teleport
    game.expect(rb"want to be teleported")
    game.send(b">.>")  # select revealed stair, then actually descend it
    game.expect(rb"You descend the stairs")
    game.expect(rb"Dlvl:2")
    game.measure("after descent")
    save(game)

saves = [entry for entry in (play / "save").iterdir() if entry.is_file()]
assert len(saves) == 1 and saves[0].stat().st_size > 0, saves
print(f"save file: {saves[0].stat().st_size} bytes")

with Game("restore") as game:
    # Wizard mode asks whether to keep the old save before continuing.
    game.expect(rb"Restoring save file")
    game.expect(rb"keep the save file")
    game.send(b"n")
    game.expect(rb"Dlvl:2")
    game.measure("restored at depth 2")
    save(game)
print("PASS: started at depth 1, descended by stairs, saved, restored at depth 2")
