# Architecture

## 1. Boot: Plymouth

- The theme is of the `script` type. `plymouth/make-assets.sh` generates its images with ImageMagick; text is drawn by the `plymouth-label` plugin (Pango).
- Modes: `boot` (progress bar), `shutdown` / `reboot` (full bar and text), `updates` / `system-upgrade` (percentage), password and question prompts.
- Display: on the Pi 5 the `vc4` DRM driver runs the screen, and Waveshare's `waveshare-35dpi-5b` overlay describes the PocketTerm35's panel. Plymouth draws to this card with its `drm` renderer.
- Kernel command line: `quiet splash plymouth.ignore-serial-consoles logo.nologo vt.global_cursor_default=0`.
- `config.txt`: `disable_splash=1` turns off the firmware's rainbow screen.
- If Raspberry Pi OS uses an initramfs, Plymouth starts from inside it and `update-initramfs -u` is needed. If the `vc4` module is not in the initramfs, Plymouth appears a little later, once the root file system is mounted (see [device-notes.md](device-notes.md)).

## 2. Login: greetd + konsolos-greeter

- greetd is a small login service; a separate program, the "greeter", draws the actual screen. They talk over a protocol of a 32-bit length in native byte order followed by JSON (`greetd-ipc(7)`).
- `konsolos-greeter` is a Qt Quick application. It needs no compositor and draws directly to KMS/DRM through EGLFS. greetd starts it as the `_greetd` user through the `greetd-greeter` PAM service, and logind gives that session access to the display and input devices. As a fallback, `_greetd` is added to the video, render and input groups.
- Flow: `create_session` → password in answer to PAM's `secret` question → `success` → `start_session ["/usr/bin/konsolos-session"]` → `success` → the greeter exits → greetd starts the session.
- If PAM asks a visible question (a one-time code, for example), the box switches to question mode.
- The last user is kept in `/var/lib/konsolos-greeter/last-user`.
- Handover from Plymouth: `greetd.service` already starts after `plymouth-quit-wait.service`; in addition, `plymouth quit --retain-splash` leaves the last frame on the screen.

Why not LightDM or SDDM: LightDM on Raspberry Pi OS runs pi-greeter (GTK) on X11 or labwc, and customising it with QML would need a second stack. SDDM supports QML themes, but for a Wayland login screen it brings its own compositor (kwin or weston), which is heavy for a 640×480 handheld. greetd with our own greeter shares its code and look with the shell.

## 3. Desktop: konsolos-shell

- A compositor written with Qt Wayland Compositor (QML). It drives the display directly through EGLFS and opens a Wayland socket named `konsolos-0`.
- `xdg-shell` windows are placed full size below the status bar (`sendMaximized`). The shell announces that it draws the decorations (`xdg-decoration`).
- The home screen shows 4×2 tiles per page; L/R change the page. Tiles come from the `AppHost` registry: Terminal, SSH, Files, System, Network, Retro console, Kadran, Pins and Apps. External commands are started with `sh -c "exec …"`, and the Wayland client's process id (`WaylandClient.processId`) tells which tile a window belongs to.
- Built-in apps are kept open in a `Loader`. `AppHost` gives each tile a number, title, colour, status text and list of tabs; the app's `statusText` updates the line under the title.
- `InputRouter` routes input. SELECT: a short press opens the switch panel, a double press the last app, holding it the home screen; in the retro console a short SELECT and SELECT+START go to the game. START opens the menu of the app in front, or quick settings on the home screen. A/B/L/R act as confirm, back and previous/next section only when no text has focus; external windows receive the letter keys as they are.
- Keyboard: Ctrl+Shift+Space switch panel, Ctrl+Shift+0…6 straight to the home screen or one of its apps, Alt+Tab between windows, Ctrl+Alt+Q close the window in front, Meta+L lock. There is no Super key on its own.
- Quick settings: network, temperature, RAM, disk; lock, turn off screen, log out, restart, shut down.
- Notifications: `Notifier` (Konsolos.Common) keeps the queue and the shell shows it with the `KNotification` strip at the top. Other processes call `Post(text, kind, category)` on `org.konsolos.Shell /Notifications` over the session bus. konsolos-retro emits `GameStateChanged(bool)` as `org.konsolos.Retro`; during a game only the `battery` and `temperature` categories are shown.
- Console mode: the Retro console tile opens konsolos-retro or brings it to the front. It runs full screen (640×480), and the shell's status bar is hidden while it is in front. If it crashes, the tile says "crashed".

### Built-in apps

Apps run inside the shell as QML modules; each has a core library, a QML module and tests. `ctest --test-dir build/cmake` runs the tests from the top directory, and `AppHost` registers the modules.

| Directory | Module | Back end | Scope |
|---|---|---|---|
| `term/` | `Konsolos.Terminal` | `konsolosterm`: libvterm + PTY | tabs, status line, key bar, appearance panel, ScrollLock game key mode |
| `ssh/` | `Konsolos.Ssh` | config.d and ssh.json, reachability | saved servers, groups, latency, connecting in the terminal |
| `files/` | `Konsolos.Files` | DirModel, FileOps, Drives (UDisks2) | folders first, git status, preview, copy/move/trash/compress |
| `sysmon/` | `Konsolos.System` | `konsolossysmon_core` | /proc readers, SystemStats, ProcessModel; services, power, updates |
| `network/` | `Konsolos.Network` | NMClient, tools, Tailscale | Wi-Fi, wired, Bluetooth, VPN, ping/DNS/tracepath/iperf3/ss |
| `assistant/` | `Konsolos.Assistant` | llama-server client (HTTP over a Unix socket); read-only system tools | Katip: a panel in the terminal, with the last command and its output as context, and on the System, Network and SSH screens, with a diagnosis of the device |
| `media/` | `Konsolos.Media` | own MPD client, FFT spectrum, libmpv | Kadran: music library and player, video player |
| `pins/` | `Konsolos.Pins` | GPIO uAPI v2, I2C_SMBUS | Pins: header map, watching, outputs, I2C scan |
| `apps/` | `Konsolos.Apps` | manifest, `.kpk`, AppRegistry | Apps: installing, removing, opening |

- Apps offer the shell `openMenu()`, `prevSection()`, `nextSection()`, `back()`, `hints`, `statusText` and `active`; text items report `acceptsText`. A/B/L/R are shell shortcuts only when no text has focus.
- The first five modules are optional (`KONSOLOS_BUILD_TERM`, `KONSOLOS_BUILD_SSH`, `KONSOLOS_BUILD_FILES`, `KONSOLOS_BUILD_SYSMON`, `KONSOLOS_BUILD_NETWORK`). If one is off, `AppHost` falls back to a `konsolos-term` command for its tile.
- SSH: saved servers are written to `~/.ssh/config.d/konsolos.conf` in OpenSSH syntax; `Include config.d/*` is added to the top of `~/.ssh/config` once and the rest is left alone. Groups and last uses are in `ssh.json`. Reachability is measured with a TCP attempt that times out after 1 second (servers behind a ProxyJump are skipped).
- System: services are read asynchronously from systemd over D-Bus. `system/polkit/60-konsolos.rules` allows starting and stopping them. Enabling at boot is left out of the rule, because that call accepts arbitrary file paths; it is done with `sudo -n systemctl`. Updates shows pending packages; Update runs `sudo apt full-upgrade`.
- Turning the screen off: `DisplayPower` switches the panel off with DRM DPMS after hiding the content. While the screen is off `InputRouter` counts as locked, so the key that wakes it does not reach the app.
- Network: `tracepath` and `iperf3` come with the installation; `tailscale` needs its own repository and is installed with `install.sh --tailscale`. A missing tool is marked "not installed". Bluetooth pairing happens inside the shell with a BlueZ agent (`Agent1`).
- Files: drives are read from UDisks2; mounting, unmounting and ejecting are asynchronous. `NetMounts` mounts saved SSH servers under `~/Network` with `sshfs`. Network paths are listed in a separate thread, and permanent deletion checks where the parent directory really is.
- Terminal: closing the last tab returns to the home screen. A tab that was opened with a command or ended with an error stays open and shows the exit code; Enter closes it, R restarts it. ScrollLock switches game key mode: when off, the terminal is a text field; when on, A is Enter, B is back and L/R change tabs.

### Katip

- `llama-server` (llama.cpp) runs as a systemd user service on the Unix socket `$XDG_RUNTIME_DIR/konsolos/assistant.sock`; it does not listen on the network. The model is Qwen3 1.7B (Q4_K_M). The service is limited with `Nice=10`, `CPUQuota=200%` and `MemoryMax=3G`.
- Requests go to the OpenAI-compatible `/v1/chat/completions` endpoint and ask for an answer that follows a JSON schema. In the terminal, the context is the last command and its output, read from the terminal's OSC 133 marks.
- On the System, Network and SSH screens, `ScreenFacts` runs read-only tools (`top`, `systemctl show`, `journalctl`, `nmcli`, `ping`, `ssh -G` and a test login) and `ScreenReport` turns their output into a finding and a list of commands. These are fixed rules, tested in `assistant/tests/tst_screenreport.cpp`. The model is asked only when the user types a question. The JSON schema limits its command to that list, because the 1.7B model made up harmful options when it wrote commands for these screens itself.
- An app offers Katip by having an `assistantTopic` property. The shell opens the panel over the app, and types a chosen command into a new terminal tab without pressing Enter.
- `Assistant` refuses requests during games (`GameStateChanged`) and videos, on a low battery and at high temperature, and stops the service after 5 idle minutes.

### Kadran

- `mpd` plays the music. `MusicPlayer` writes `~/.config/mpd/mpd.conf` if there is none and starts the user's `mpd.socket` unit; the socket exists only at `$XDG_RUNTIME_DIR/mpd/socket`. The client speaks the MPD text protocol itself and keeps a separate connection for `idle`.
- The spectrum is read from mpd's fifo output (44100:16:2) and drawn with our own FFT in 32 bands.
- Video is drawn into a `QQuickFramebufferObject` with libmpv's render API. With `hwdec=auto-copy`, the Pi 5 decodes HEVC in hardware.

### Pins

- GPIO is driven directly through the kernel's uAPI v2 (`linux/gpio.h`); the chip is found by its `pinctrl-rp1` label. Edge events are read with a `QSocketNotifier`. When the panel closes, outputs are turned back into inputs and every line is released.
- GPIO0–4 are used by the device and locked. The I2C scan follows `i2cdetect` (`I2C_SMBUS` quick write or read) and shows addresses claimed by a driver as UU.

### App framework

- A community app is a `.kpk` (zip) package with `manifest.toml`, QML files and an icon. Before it is unpacked, `unzip -Z` lists it, and its paths, links and size are checked.
- Each app runs in a `konsolos-app-runner` process and connects to the shell as a Wayland client. `NetworkGate` refuses requests to hosts that are not in the manifest, `ImportGate` refuses QML imports that are not allowed, and the `KApp` singleton is the app's way to its files.
- The interface components are in the `Konsolos.UI` module. Details: [app-development.md](app-development.md).

### Retro console: frame timing and GPU cores

- The panel offers only 75 Hz, while most games produce 60 frames. `FramePacer` tracks the game's place on the screen as a continuous frame position: in *Smooth* mode, a refresh that falls across two frames blends them in proportion to their time; in *Sharp* mode, repeated frames come at even intervals. It is plain C++ and tested with jittery clocks in `pacer_test`.
- `HwRender` gives cores that ask for `RETRO_ENVIRONMENT_SET_HW_RENDER` an OpenGL ES 3 context shared with the scene graph. The core draws to a single fixed target, because some cores ask for the target only once; each frame is copied into a ring and shown after a fence (`glFenceSync`). The Pi 5 has no desktop OpenGL 3.3, so cores that ask for OpenGL Core are rejected and the ready-made N64, Dreamcast and PSP builds cannot be used.
- A core is loaded, run and unloaded in a single thread; some keep thread-bound state.

### Known limit: external clients

Qt's compositor offers `wl_seat` version 4 and `wl_data_device_manager` version 1. **foot** needs at least `wl_seat` 5 and `wl_data_device_manager` 3 and therefore does not open; Qt and GTK applications and weston-terminal work. The built-in terminal (`Konsolos.Terminal`) runs inside the shell, so daily use is not affected; `konsolos-term` is only the fallback when that module is not built.

## Languages

- The interface's strings are Turkish in the source and translated through Qt (`i18n/<lang>.po`, embedded in the programs). `installTranslations()` loads the catalogue of the system language and falls back to English when there is none.
- The shell scripts carry English messages, `t "Installed: %s" "$name"`. `system/lib/konsolos/i18n.sh` reads `i18n/cli/<lang>.po` directly, so it needs neither gettext nor a generated locale.

## Display setup (EGLFS)

`/etc/konsolos/eglfs-kms.json` is written during installation for the card found by `scripts/konsolos-find-drm.sh`. On the Pi 5, `v3d` (rendering only) and `vc4` (display) are separate DRM cards and their numbers are not fixed. The connector name varies between devices; the install script finds the connected one and writes it to the JSON (HDMI-A-1 on this device, HDMI1 in Qt).
