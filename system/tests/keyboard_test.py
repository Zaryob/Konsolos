"""konsolos-keyboard against a stand-in for the keyboard's Python prompt, on a pseudo terminal.

keyboard_test.py <konsolos-keyboard> [code.py to use instead of the small one below]
"""
import io
import os
import pathlib
import subprocess
import sys
import tempfile
import threading
import tty

TOOL = sys.argv[1]
CODE = b"""class Keyboard:
    def run(self):
        while True:
            self.processor.process()
            time.sleep(Config.SCAN_INTERVAL)
""".replace(b"\n", b"\r\n")
if len(sys.argv) > 2:
    CODE = pathlib.Path(sys.argv[2]).read_bytes()

box = pathlib.Path(tempfile.mkdtemp())
disk = box / "disk"
disk.mkdir()
(disk / "code.py").write_bytes(CODE)
(box / "run").mkdir()
master, slave = os.openpty()
tty.setraw(slave)


class Board(threading.Thread):
    """Answers like CircuitPython: friendly prompt, raw prompt, reload."""
    broken = False          # the program ends with an error once our part is in
    damages = False         # writes something else than it was given

    def path(self, p):
        return str(disk / p.lstrip("/"))

    def execute(self, code, names):
        fake = type("os", (), dict(
            listdir=lambda p: sorted(os.listdir(self.path(p))), sync=lambda: None,
            remove=lambda p: os.remove(self.path(p)),
            rename=lambda a, b: os.rename(self.path(a), self.path(b))))
        out = io.StringIO()

        def opened(p, mode="r"):
            f = open(self.path(p), mode)
            if "w" in mode and self.damages:
                write = f.write
                return type("f", (), dict(write=lambda _, d: write(d[:-1] + b"?"), close=lambda _: f.close()))()
            return f

        names.update(open=opened, print=lambda *a: out.write(" ".join(map(str, a)) + "\r\n"))
        error = ""
        try:
            exec(code.replace("import os\n", "").replace("import binascii\n", ""),
                 names | {"os": fake, "binascii": __import__("binascii")}, names)
        except Exception as e:
            error = f"Traceback (most recent call last):\r\n{type(e).__name__}: {e}\r\n"
        return out.getvalue(), error

    def run(self):
        names, raw, line = {}, False, b""

        def say(t):
            os.write(master, t.encode())

        while True:
            for c in os.read(master, 4096):
                c = bytes([c])
                if c == b"\x03":
                    line = b""
                    say("\r\nKeyboardInterrupt\r\nCode done running.\r\n>>> " if not raw else "")
                elif c == b"\x01":
                    raw, line = True, b""
                    say("raw REPL; CTRL-B to exit\r\n>")
                elif c == b"\x02":
                    raw, line = False, b""
                    say("\r\n>>> ")
                elif c == b"\x04" and raw:
                    out, error = self.execute(line.decode(), names)
                    line = b""
                    say(f"OK{out}\x04{error}\x04>")
                elif c == b"\x04":
                    names = {}
                    ours = b"konsolos_link" in (disk / "code.py").read_bytes()
                    say("soft reboot\r\ncode.py output:\r\n")
                    if ours and self.broken:
                        say("Traceback (most recent call last):\r\nCode done running.\r\n")
                    elif ours and (disk / "konsolos_link.py").exists():
                        say("konsolos_link ready\r\n")
                else:
                    line += c


board = Board(daemon=True)
board.start()


def tool(name, code=0):
    env = os.environ | {"KONSOLOS_KEYBOARD_PORT": os.ttyname(slave), "XDG_DATA_HOME": str(box / "data"),
                        "XDG_RUNTIME_DIR": str(box / "run"), "KONSOLOS_KEYBOARD_WAIT": "0.5"}
    p = subprocess.run([sys.executable, TOOL, name], env=env, capture_output=True, text=True, timeout=60)
    assert p.returncode == code, (name, p)
    assert not list((box / "run").iterdir()), "the shell would wait for ever"
    return p.stdout + p.stderr


def now():
    return {p.name: p.read_bytes() for p in disk.iterdir()}


sold = {"code.py": CODE}
link = (pathlib.Path(__file__).parent / "../keyboard/konsolos_link.py").read_bytes()

assert "no backup" in tool("restore", 1) and now() == sold
assert "without" in tool("status") and now() == sold

# What does not read back the same never gets the name of the program.
board.damages = True
assert "nothing was changed" in tool("install", 1) and now() == sold
board.damages = False

tool("install")
assert now()["konsolos_link.py"] == link and len(now()) == 2
assert b"HostLink(self, CustomKeycodes)" in now()["code.py"] and now()["code.py"].count(b"while True:") == CODE.count(b"while True:")
compile(now()["code.py"], "code.py", "exec")
installed = now()
assert "up to date" in tool("status")
tool("install")             # again: the same, and the backup is still the program as sold
assert now() == installed
tool("restore")
assert now() == sold

# With an error in it the keyboard gets its own program back by itself.
board.broken = True
assert "works as before" in tool("install", 1) and now() == sold
board.broken = False

# Another program is left alone.
(disk / "code.py").write_bytes(b"print('something else')\n")
assert "another program" in tool("install", 1) and now() == {"code.py": b"print('something else')\n"}
print("ok")
