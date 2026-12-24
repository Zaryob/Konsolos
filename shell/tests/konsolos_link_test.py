"""system/keyboard/konsolos_link.py with a stand-in keyboard: konsolos_link_test.py <file>"""
import contextlib
import importlib.util
import io
import sys
import types

sent = ""
now = (1 << 29) - 3000          # the clock of the keyboard wraps around here


class Runtime:
    @property
    def serial_bytes_available(self):
        return len(sent)


class Input:
    def read(self, n):
        global sent
        got, sent = sent[:n], sent[n:]
        if got == "\udc80":
            raise UnicodeError
        return got


sys.modules["supervisor"] = types.SimpleNamespace(runtime=Runtime(), ticks_ms=lambda: now % (1 << 29))
spec = importlib.util.spec_from_file_location("konsolos_link", sys.argv[1])
link = importlib.util.module_from_spec(spec)
spec.loader.exec_module(link)

log = []
pwm = {"bl_pwm": 5000, "ad_pwm": 32700}
pins = types.SimpleNamespace(
    set_pin=lambda name, value: log.append((name, value)),
    get_pwm_value=pwm.get,
    set_pwm_value=pwm.__setitem__)
hid = types.SimpleNamespace(is_initialized=True, press_consumer=log.append, release_consumer=lambda: log.append("up"))
codes = types.SimpleNamespace(FN_MUTE=-101, FN_VOLUME_DOWN=-102, FN_VOLUME_UP=-103, FN_BL_CONTROL_SCREEN=-105)
special = {code: (lambda c=code: log.append(c)) for code in (-101, -102, -103, -105)}
special[-106] = lambda: log.append("dark")
keyboard = types.SimpleNamespace(pin_manager=pins, hid=hid, processor=types.SimpleNamespace(_special_functions=special))


def poll(text):
    global sent
    sent = text
    out = io.StringIO()
    stdin, sys.stdin = sys.stdin, Input()
    try:
        with contextlib.redirect_stdout(out):
            host.poll()
    finally:
        sys.stdin = stdin
    return out.getvalue()


def press(code):
    log.clear()
    special[code]()
    return list(log)


out = io.StringIO()
with contextlib.redirect_stdout(out):
    host = link.HostLink(keyboard, codes)
assert out.getvalue() == "konsolos_link ready\n"

# Without Konsolos everything is as it was.
assert [press(c) for c in (-101, -102, -103, -106)] == [[-101], [-102], [-103], ["dark"]]
assert poll("AT\r\nBL\nBL x\nBL 1000000000000000000000000000000\n") == ""
assert pwm["bl_pwm"] == 5000

# Brightness: 100 is a PWM of 0.
for text, value in (("BL 100\n", 0), ("BL 0\n", 65535), ("BL 40\n", 65535 - 26214), ("BL 250\n", 0)):
    poll(text)
    assert pwm["bl_pwm"] == value, (text, pwm)

# A hello in two pieces; the amplifier is opened, once.
assert poll("KONSO") == ""
log.clear()
assert poll("LOS 1\n") == "konsolos_link: 0\n"
assert log == [("gp19", False)] and pwm["ad_pwm"] == 65535
pwm["ad_pwm"] = 1
now += 4000                     # over the wrap
poll("KONSOLOS 1\n")
assert pwm["ad_pwm"] == 1
assert [press(c) for c in (-101, -103, -102, -106)] == [[0xE2, "up"], [0xE9, "up"], [0xEA, "up"], ["dark"]]

# Konsolos is gone: by its own word, and by its silence.
poll("KONSOLOS 0\n")
assert press(-103) == [-103]
poll("KONSOLOS 1\n")
assert press(-103) == [0xE9, "up"]
now += 10001
assert press(-103) == [-103]

# The screen: Fn+C is passed on while Konsolos runs, which then turns the backlight off.
assert press(-105) == [-105]
poll("SCREEN 0\n")               # nobody there who would turn it on again
assert ("gp21", True) not in log
poll("KONSOLOS 1\n")
out = io.StringIO()
with contextlib.redirect_stdout(out):
    assert press(-105) == []
assert out.getvalue() == "konsolos_link screen key\n"
log.clear()
poll("SCREEN 0\n")
assert log == [("gp21", True)]
poll("SCREEN 1\n")
assert log[-1] == ("gp21", False)
poll("SCREEN 0\n")
now += 10001
poll("")
assert log[-1] == ("gp21", False), "dark without Konsolos"

# Rubbish on the line does no harm.
poll("\udc80KONSOLOS 1\n")
assert poll("\nKONSOLOS 1\n").startswith("konsolos_link:")
