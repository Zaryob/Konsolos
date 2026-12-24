# Konsolos's addition to the PocketTerm35 keyboard. Runs on its microcontroller, called from
# the keyboard's own loop; konsolos-keyboard puts it there.
#
# Lines from the serial port:
#   KONSOLOS 1   Konsolos is running (every 4 s): the volume keys are sent as real keys
#   KONSOLOS 0   it has ended: they change the speaker's amplifier again
#   BL <0-100>   brightness in percent
#   SCREEN <0|1> backlight off or on
# Fn+C asks Konsolos to turn the screen off or on, instead of doing it alone.
import sys

import supervisor

FULL = 65535
HOST_LOST_MS = 10000
LONGEST_LINE = 24
# USB consumer keys
MUTE, VOLUME_UP, VOLUME_DOWN = 0xE2, 0xE9, 0xEA
TICKS = 1 << 29


class HostLink:
    def __init__(self, keyboard, codes):
        self._keyboard = keyboard
        self._line = ""
        self._heard = None
        self._dark = False
        special = keyboard.processor._special_functions
        for code, usage in ((codes.FN_MUTE, MUTE), (codes.FN_VOLUME_UP, VOLUME_UP),
                            (codes.FN_VOLUME_DOWN, VOLUME_DOWN)):
            special[code] = self._key(usage, special[code])
        special[codes.FN_BL_CONTROL_SCREEN] = self._screen_key(special[codes.FN_BL_CONTROL_SCREEN])
        print("konsolos_link ready")

    def _key(self, usage, original):
        def press():
            if not self.host_present():
                original()
            elif self._keyboard.hid.is_initialized:
                self._keyboard.hid.press_consumer(usage)
                self._keyboard.hid.release_consumer()
        return press

    def _screen_key(self, original):
        def press():
            if self.host_present():
                print("konsolos_link screen key")
            else:
                original()
        return press

    def _screen(self, on):
        self._dark = not on
        self._keyboard.pin_manager.set_pin("gp21", not on)

    def host_present(self):
        if self._heard is None:
            return False
        return (supervisor.ticks_ms() - self._heard) % TICKS < HOST_LOST_MS

    def poll(self):
        # Nobody is left to turn the backlight on again.
        if self._dark and not self.host_present():
            self._screen(True)
        # Whatever arrives, the keyboard goes on.
        try:
            while supervisor.runtime.serial_bytes_available:
                c = sys.stdin.read(1)
                if c == "\n" or c == "\r":
                    line, self._line = self._line, ""
                    self._run(line)
                elif len(self._line) < LONGEST_LINE:
                    self._line += c
        except Exception:
            self._line = ""

    def _run(self, line):
        pins = self._keyboard.pin_manager
        if line == "KONSOLOS 1":
            if not self.host_present():
                # From now on Konsolos sets how loud it is, so the amplifier is fully open.
                pins.set_pin("gp19", False)
                pins.set_pwm_value("ad_pwm", FULL)
            self._heard = supervisor.ticks_ms()
            print("konsolos_link:", pins.get_pwm_value("bl_pwm"))
        elif line == "KONSOLOS 0":
            self._heard = None
        elif line == "SCREEN 0" and self.host_present():
            self._screen(False)
        elif line == "SCREEN 1":
            self._screen(True)
        elif line.startswith("BL "):
            percent = min(100, max(0, int(line[3:])))
            pins.set_pwm_value("bl_pwm", FULL - FULL * percent // 100)
