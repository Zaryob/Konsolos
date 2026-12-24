# Installation

*[Türkçe](tr/installation.md)*

Konsolos is installed on top of Raspberry Pi OS Trixie (Debian 13). The install script installs the packages it needs, builds from source and puts the files in place. Have a look at [device-notes.md](device-notes.md) first.

```sh
sudo apt install git                 # if it is not there yet
git clone https://github.com/Zaryob/Konsolos.git
cd Konsolos
sudo scripts/install.sh --dry-run   # shows what it would do, changes nothing
sudo scripts/install.sh             # packages + build + files; leaves the display manager alone
sudo systemctl stop lightdm && sudo systemctl start greetd   # try it once
sudo scripts/install.sh --enable --no-deps --only greeter    # start Konsolos on every boot
```

| Option | What it does |
|---|---|
| `--dry-run` | Prints the commands without changing anything |
| `--no-deps` | Installs no packages; only lists the missing ones |
| `--tailscale` | Adds Tailscale's own repository and installs the `tailscale` package |
| `--only LAYER` | Installs a single layer: `plymouth`, `greeter` or `shell` |
| `--enable` | Enables greetd at boot |

The screen needs Waveshare's overlay file, `waveshare-35dpi-5b.dtbo`, in `/boot/firmware/overlays/`. It is not part of Raspberry Pi OS; the installer warns if it is missing.

## What the installer changes on the system

- `/usr/share/polkit-1/rules.d/60-konsolos.rules`: a user in the `sudo` group, in a session at the device itself, can start and stop services without a password. If you do not want that, put an empty file with the same name in `/etc/polkit-1/rules.d/`.
- `/usr/lib/sysctl.d/90-konsolos-sysrq.conf`: turns off the kernel's SysRq shortcuts, because the SELECT button sends SysRq.
- The system journal becomes persistent, so the cause of an unexpected shutdown can be read after the next boot.
- Runtime tools: PipeWire (sound), `tracepath`, `iperf3`, `sshfs`, `tmux`, `mpd`, the Terminus font and, if the repository is enabled, `7zip-rar`.

The script keeps backups of `cmdline.txt`, `config.txt` and `/etc/greetd/config.toml` in `/var/backups/konsolos/`. To go back:

```sh
sudo scripts/uninstall.sh
```

If the login screen does not come up, connect over SSH or switch to another console with `Ctrl+Alt+F2` and run `uninstall.sh` there.

## Language

The interface and the command-line tools follow the system language. English and Turkish are included; with any other language Konsolos is in English. To change the language, choose a locale with `sudo dpkg-reconfigure locales` (`tr_TR.UTF-8` for Turkish) and restart the device.

To set the language of Konsolos alone, add `export KONSOLOS_LANG=tr` to `~/.config/konsolos/env` and log in again. This applies to the session, not to the login screen.

You can add a language by translating two files: see [i18n/README.md](../i18n/README.md).

## Optional parts

The installer brings no game emulators. Choose them on the screen: **6** (Retro console) → **X** (Emulators); see [emulators.md](emulators.md).

```sh
konsolos-assistant install # Katip, the local language model: 1.1 GB
```

## User settings

| File | Contents |
|---|---|
| `~/.config/konsolos/konsolos.conf` | `[display] off_after_minutes`: minutes until the idle screen turns off (0 = never); `[terminal]`: font, size, theme ([term/README.md](../term/README.md)); `[retro]`: motion and scaling ([retro/README.md](../retro/README.md)) |
| `~/.config/konsolos/apps.json` | Home screen tiles. Replaces the whole default list (`shell/data/apps.json`) if present; otherwise `/etc/konsolos/apps.json` is used |
| `~/.config/konsolos/retro/input.json` | Game buttons |
| `~/.config/konsolos/retro/cores.json` | Preferred core per system |
| `~/.ssh/config.d/konsolos.conf` | Servers saved by the SSH app |
