<h1 align="center">Konsolos</h1>

<p align="center">
  <b>A from-scratch interface for a Linux computer that fits in your pocket.</b><br>
  For the Raspberry Pi 5 based Waveshare PocketTerm35, from the boot screen to the games.
</p>

<p align="center">
  <img src="docs/img/home.png" width="640" alt="The Konsolos home screen">
</p>

<p align="center">
  <a href="docs/user-guide.md">User guide</a> ·
  <a href="docs/installation.md">Installation</a> ·
  <a href="docs/emulators.md">Games</a> ·
  <a href="docs/app-development.md">Writing apps</a> ·
  <a href="docs/development.md">Development</a> ·
  <a href="README.tr.md">Türkçe</a>
</p>

---

The PocketTerm35 has a 3.5-inch 640×480 touch screen, a 67-key keyboard and game buttons. Desktop Linux does not fit on that screen, so Konsolos replaces it with an interface made for this size and these keys. The bar at the bottom of the screen always shows which key does what.

## What is in it

| | |
|---|---|
| <img src="docs/img/terminal.png" width="400" alt="Terminal"> | **Terminal**: tabs, a game key mode, fonts and colour themes. Reconnects a dropped SSH session in the same tab. |
| <img src="docs/img/katip.png" width="400" alt="Katip"> | **Katip**: a small language model that runs on the device. It explains the last error and suggests commands, but never runs them. |
| <img src="docs/img/files.png" width="400" alt="Files"> | **Files**: USB drives, trash, Git status, and SSH servers opened like local folders. |
| <img src="docs/img/kadran.png" width="400" alt="Kadran"> | **Kadran**: a music player built on MPD, internet radio, podcasts, and a video player with chapters and subtitles. |
| <img src="docs/img/retro-games.png" width="400" alt="Retro console"> | **Retro console**: a libretro front end for systems from the NES to the PlayStation, Nintendo 64, Dreamcast and PSP, with save states and frame pacing for the 75 Hz panel. |
| <img src="docs/img/pins.png" width="400" alt="Pins"> | **Pins**: the GPIO header, live. Watch pins, drive outputs, scan the I2C bus. |
| <img src="docs/img/network.png" width="400" alt="Network"> | **Network**: Wi-Fi, Bluetooth pairing, ping, DNS, open ports, Tailscale. |
| <img src="docs/img/apps.png" width="400" alt="Apps"> | **Apps**: every app on the device. Community apps are written in QML and have a permission screen and a process of their own. |

There is also a Plymouth boot theme, a greetd login screen, a lock screen, an SSH server list, a system monitor and notifications. The interface comes in English and Turkish.

## How it works

```
Pi firmware → kernel → Plymouth "konsolos"
   → greetd → konsolos-greeter (EGLFS)
   → login → konsolos-shell (EGLFS + Qt Wayland compositor)
        ├─ built-in apps (QML modules)
        ├─ konsolos-retro (libretro, separate process)
        └─ konsolos-app-runner (community apps, separate processes)
```

The shell is a Wayland compositor written with Qt 6. It runs directly on KMS/DRM, with no desktop environment in between. More in [architecture.md](docs/architecture.md).

## Installation

On a PocketTerm35 with Raspberry Pi OS Trixie:

```sh
git clone https://github.com/Zaryob/Konsolos.git
cd Konsolos
sudo scripts/install.sh --dry-run   # see what it would do first
sudo scripts/install.sh
```

Options, what changes on the system and how to go back: [docs/installation.md](docs/installation.md).

## About the device

- The game buttons are not a separate gamepad; they arrive as keyboard keys. START is Pause, SELECT is SysRq, and A/B/X/Y/L/R send the same codes as those letters. That is why Konsolos treats A/B/L/R as shortcuts only when you are not in a text field.
- The battery level does not reach software, so the interface shows no percentage.
- The panel offers 640×480 only at 75 Hz.

All measurements: [docs/device-notes.md](docs/device-notes.md).

## Contributing

Code, comments and documentation are in English. Konsolos speaks English and Turkish, and [a new language](i18n/README.md) takes two translated files. See [CONTRIBUTING.md](CONTRIBUTING.md).

No games, BIOS files or other copyrighted material go into this repository. The games, music and videos in the screenshots are test files generated for this project.

## Licence

[GPL-3.0](LICENSE).
