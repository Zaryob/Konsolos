# PocketTerm35 device notes

What we measured on a real device, and where to look when something does not work.

## Measurements, 20–21 December 2026

- Board: Raspberry Pi 5 Model B Rev 1.1 with 16 GB of RAM.
- Input devices (`/proc/bus/input/devices`): "My Company My Custom Pico Keyboard", "My Company My Custom Pico Mouse", "1-005d Goodix Capacitive TouchScreen", "pwr_button". There is no joystick or gamepad device; the game buttons arrive as keyboard keys.
- Game buttons (`evtest --grab /dev/input/event0`): START → `KEY_PAUSE` (119), SELECT → `KEY_SYSRQ` (99), A/B/X/Y → `KEY_A`/`KEY_B`/`KEY_X`/`KEY_Y`, L/R → `KEY_L`/`KEY_R`, D-pad → `KEY_UP`/`KEY_DOWN`/`KEY_LEFT`/`KEY_RIGHT`.
- A/B/X/Y/L/R send **the same codes** as the letters on the keyboard, so the two cannot be told apart. Shortcuts that must always work use START, SELECT or keys that are not letters.
- Fn layer: `KEY_HOME`, `KEY_END`, `KEY_PAGEUP`, `KEY_PAGEDOWN`, `KEY_SCROLLLOCK`, `KEY_INSERT`, `KEY_ESC`, `KEY_PREVIOUSSONG`, `KEY_PLAYPAUSE`, `KEY_NEXTSONG`, and `KEY_LEFTMETA`+`KEY_L` together. One Fn combination switches the screen off in hardware, without an input event. The device also reports `KEY_POWER` and `KEY_SLEEP`.
- Battery: no battery information reaches software. `/sys/class/power_supply` is empty, the PMIC's `BATT_V` reads 0.0026 V, and the keyboard controller's serial port sends no battery data. Waveshare's documentation mentions only the lights on the board.
- Display: the panel is on the HDMI-A-1 connector of `/dev/dri/card0` (not DPI) and identifies as "YDK WS-35-640"; `config.txt` contains `dtoverlay=waveshare-35dpi-5b`. Modes: 640×480 at 75 Hz (preferred) and 800×600 at 75 Hz. **There is no 60 Hz mode**, so `FramePacer` maps 60 Hz games to the panel (see [architecture.md](architecture.md)).
- Sound: only `vc4-hdmi-0` and `vc4-hdmi-1` (HDMI audio) exist. konsolos-retro through QAudioSink and PipeWire had no underruns or overruns in a 30-second game session.
- konsolos-retro with an FCEUmm core built from source: a game uses about 10% CPU at 48 °C, without throttling.
- konsolos-shell: Qt's default `wayland-egl` buffer integration garbled GL clients (tiled buffers on the Pi 5). `linux-dmabuf-unstable-v1` fixes this and is the shell's default.
- `kernel.sysrq` was 438 before installation; the installer sets it to 0.
- EGLFS output: the installer finds the connected connector and writes `/etc/konsolos/eglfs-kms.json` for it (HDMI1 on this device).

## Measurements, 22 December 2026

- GPIO: the header is on the `pinctrl-rp1` chip. GPIO0–3 (ID EEPROM and I2C) and GPIO4 (the touch screen's interrupt line) are used by the device itself; Pins shows them as locked.
- I2C-1 scan: only `0x14` and `0x5d` answer, and both are claimed by a driver (UU).
- Video: a 1080p HEVC sample was decoded in hardware, with correct picture and subtitles. H.264 is decoded on the CPU.
- Katip (Qwen3 1.7B, Q4_K_M, 2 threads): ready in 4 seconds, answers in 11–17 seconds, 2.5 GB of memory. The service is limited to 3 GB.
- Power log over one night: the supply did not drop below 5.04 V, there was no throttling, and the CPU stayed between 59 and 71 °C.

## Display

```sh
cat /proc/device-tree/model                 # Raspberry Pi 5 ...
grep -E 'dpi|dwc2|i2c_arm' /boot/firmware/config.txt
ls /boot/firmware/overlays/ | grep -i waveshare
scripts/konsolos-find-drm.sh                # card and connected connector
cat /sys/class/drm/card*-HDMI-A-*/modes     # 640x480 and 800x600
```

- `device` in `/etc/konsolos/eglfs-kms.json` must be the card that `konsolos-find-drm.sh` reports.
- If the connector has an unexpected name, look for the real one in the output of `QT_LOGGING_RULES=qt.qpa.*=true konsolos-shell` and correct the JSON.
- If the picture is upside down or sideways, `QT_QPA_EGLFS_ROTATION` does not help with Qt Quick; rotate in `config.txt` (`display_lcd_rotate` or the overlay's parameter) or in QML.

## Plymouth

```sh
plymouth-set-default-theme              # konsolos
lsinitramfs /boot/firmware/initramfs_2712 | grep -E 'vc4|plymouth' | head
cat /proc/cmdline                       # is "quiet splash ..." there?
sudo plymouthd --debug --debug-file=/tmp/ply.log; sudo plymouth show-splash; sleep 5; sudo plymouth quit
```

- If the theme never appears: without `vc4` in the initramfs, Plymouth finds the screen late. Add `vc4` to `/etc/initramfs-tools/modules` and run `update-initramfs -u`.
- Waveshare's FAQ says that, depending on the Pi 5's EEPROM settings, the picture can be garbled during boot. Rule that out before blaming Plymouth.

## Keyboard and game buttons

```sh
sudo apt install evtest
sudo evtest    # choose the device named like "My Custom Pico Keyboard"
```

- There is no Super key on its own; Meta arrives only as `KEY_LEFTMETA`+`KEY_L` on the Fn layer, and the lock shortcut is bound to that.

## Battery

```sh
ls /sys/class/power_supply/
cat /sys/class/power_supply/*/type /sys/class/power_supply/*/capacity 2>/dev/null
sudo i2cdetect -y 1
```

- If a device of type `Battery` appears one day, the code reads it. For another source, a small service can write `78` or `78 charging` to `/run/konsolos/battery`; the code looks there too.

## Login screen

```sh
sudo systemctl stop lightdm
sudo systemctl start greetd
journalctl -u greetd -b
cat /var/lib/konsolos-greeter/greeter.log
```

- If the greeter cannot open the display, check `_greetd`'s access to `/dev/dri/card*` and `/dev/input/event*` (`loginctl session-status`, `getfacl /dev/dri/card1`).

## Shell

```sh
cat ~/.local/state/konsolos/shell.log
```

- Terminal, SSH, Files, System and Network run inside the shell. If a tile falls back to an external command, its `KONSOLOS_BUILD_*` option may be off.
- The Network app talks to NetworkManager over D-Bus, the default in Raspberry Pi OS since Bookworm.
- Starting and stopping services is allowed by `/etc/polkit-1/rules.d/60-konsolos.rules`: the `sudo` group, a local and active session, `.service` and `.timer` units only.
- In Files, USB drives are mounted through UDisks2, and saved SSH servers are mounted with `sshfs` under `~/Network/<name>` (`grep sshfs /proc/self/mountinfo`).
