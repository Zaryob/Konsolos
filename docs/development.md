# Development

## Building

Requirements (package names on Raspberry Pi OS Trixie / Debian 13):

```sh
sudo apt install cmake ninja-build g++ pkg-config qt6-base-dev qt6-declarative-dev qt6-wayland-dev \
  qt6-wayland qt6-multimedia-dev qt6-tools-dev qt6-l10n-tools libspeexdsp-dev libvterm-dev \
  libpam0g-dev libdrm-dev libmpv-dev qml6-module-qtquick-layouts \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript qml6-module-qtwayland-compositor \
  fonts-jetbrains-mono fonts-inter imagemagick
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
ctest --test-dir build/cmake
```

Konsolos builds with Qt 6.8 LTS and later (Trixie ships Qt 6.8). Without `libpam0g-dev` the lock screen cannot check passwords; without `libdrm-dev`, "Turn off screen" cannot switch the panel off.

The layers can be switched on and off with `KONSOLOS_BUILD_GREETER`, `KONSOLOS_BUILD_SHELL`, `KONSOLOS_BUILD_RETRO`, `KONSOLOS_BUILD_TERM`, `KONSOLOS_BUILD_SYSMON`, `KONSOLOS_BUILD_SSH`, `KONSOLOS_BUILD_NETWORK` and `KONSOLOS_BUILD_FILES` (all on by default). Katip, Kadran, Pins and the app framework are built together with the shell.

## Code layout

Code, comments and identifiers are in English. The source language of the interface is Turkish: user-visible strings are written in Turkish in the QML and C++ code and marked with `qsTr()` / `tr()`. The shell scripts are English and use `t "…"`. See [CONTRIBUTING.md](../CONTRIBUTING.md).

```
plymouth/        Plymouth theme and the script that generates its images
greeter/         greetd login screen (C++ greetd IPC client + QML)
shell/           Wayland compositor shell, AppHost registry, input router, notifications
common/          shared QML module (Konsolos.Common): theme, icons, status and hint bars
term/            Konsolos.Terminal: libvterm + PTY terminal, tabs, appearance panel
ssh/             Konsolos.Ssh: saved servers, config.d and ssh.json
files/           Konsolos.Files: directory model, file operations, UDisks2 drives, sshfs network folders
sysmon/          Konsolos.System: /proc readers, process model, services
network/         Konsolos.Network: NetworkManager, Bluetooth (BlueZ), tools, Tailscale status
assistant/       Konsolos.Assistant: Katip, a client for a local llama-server
media/           Konsolos.Media: Kadran, MPD client, radio, podcasts, spectrum, libmpv video
settings/        Konsolos.Settings: appearance, screen, sound
pins/            Konsolos.Pins: GPIO uAPI v2, I2C scan
ui/              Konsolos.UI: components for community apps, and KApp
apps/            app framework: manifest, .kpk packages, konsolos-app-runner, the Apps screen
retro/           libretro front end (konsolos-retro)
examples/        example community app
i18n/            translation catalogue (.pot) and languages (.po)
system/          greetd, polkit, systemd, journald and EGLFS settings, session scripts, command-line tools
scripts/         install, uninstall, DRM card detection, desktop tests
tools/           mock-greetd.py
docs/            documentation and screenshots
```

Architecture and boot chain: [architecture.md](architecture.md).

### Built-in apps

The tiles on the home screen come from the `AppHost` registry. Terminal, SSH, Files, System, Network, Kadran, Pins and Apps open inside the shell as QML modules; each one has a core library, a QML module and tests. The retro console starts the `konsolos-retro` process and community apps start `konsolos-app-runner`; both connect to the shell as Wayland clients.

What a built-in app exposes to the shell:

- `openMenu()`: START; opens or closes the app's menu.
- `prevSection()` / `nextSection()`: L/R; switches section or tab.
- `back()`: B; closes an open panel, returns `true` if it handled the key.
- `hints`: list of key hints (`{ key, label, trailing }`).
- `statusText`: the line under the tile's title; `active`: whether the app is in front.
- Text items report that they hold text focus through `acceptsText`; A/B/L/R are shortcuts only when no text has focus.

### Sending a notification

The shell owns the name `org.konsolos.Shell` on the session bus:

```sh
gdbus call --session --dest org.konsolos.Shell --object-path /Notifications \
  --method org.konsolos.Notifications.Post "Backup finished" ok general
```

The kind is `info`, `ok`, `warn` or `error`; the category is `general`, `battery` or `temperature`. While a game is running only `battery` and `temperature` are shown; the rest appear when the game ends.

## Translations

The interface is translated in `i18n/<lang>.po` and the shell scripts in `i18n/cli/<lang>.po`. When strings change in the code, refresh the catalogue and then edit the `.po` files with a gettext tool such as Poedit:

```sh
scripts/i18n-update.sh
```

The build embeds the interface's translations in the programs; the scripts read theirs at run time. The language is taken from the system locale, with English for any language that has no catalogue. To try one:

```sh
KONSOLOS_LANG=tr build/cmake/shell/konsolos-shell --window
KONSOLOS_LANG=tr system/bin/konsolos-emulator help
```

English and Turkish are complete. Details: [i18n/README.md](../i18n/README.md).

## Trying it on a desktop

```sh
# Plymouth theme (needs plymouth, plymouth-x11, plymouth-label, xvfb)
sudo -E scripts/test/plymouth-preview.sh --xvfb
sudo -E PREVIEW_MODES=shutdown scripts/test/plymouth-preview.sh --xvfb

# Login screen with a mock greetd (needs xvfb, xdotool)
scripts/test/greeter-test.sh

# Shell and built-in apps
scripts/test/shell-test.sh

# Emulator install script (offline, in a temporary home; needs gcc, curl, unzip)
scripts/test/emulator-test.sh
```

Screenshots go to `build/preview/`. To try things by hand in a window:

```sh
tools/mock-greetd.py /tmp/greetd.sock --user pi:password &
GREETD_SOCK=/tmp/greetd.sock build/cmake/greeter/konsolos-greeter --window

PATH="$PWD/system/bin:$PATH" build/cmake/shell/konsolos-shell --window
```

## Known limits

- The **foot** terminal does not open under Qt's Wayland compositor (foot wants `wl_seat` version 5, the Qt 6 compositor offers version 4). The built-in terminal runs inside the shell, so daily use is not affected.
- The Pi 5 has no desktop OpenGL 3.3. libretro cores that ask for OpenGL Core are rejected; the N64, Dreamcast and PSP cores are built on the device with GLES.
