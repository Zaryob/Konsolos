# Installation

*[Türkçe](tr/installation.md)*

Konsolos is installed on top of Raspberry Pi OS Trixie (Debian 13). The install script installs the packages it needs, builds from source and puts the files in place. Have a look at [device-notes.md](device-notes.md) first.

```sh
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
| `--remove-old` | Removes files left from the old `pt35` name |

## What the installer changes on the system

- `/etc/polkit-1/rules.d/60-konsolos.rules`: a user in the `sudo` group, in a session at the device itself, can start and stop services without a password. Delete this file if you do not want that.
- `/etc/sysctl.d/90-konsolos-sysrq.conf`: turns off the kernel's SysRq shortcuts, because the SELECT button sends SysRq.
- The system journal becomes persistent, so the cause of an unexpected shutdown can be read after the next boot.
- Runtime tools: `tracepath`, `iperf3`, `sshfs`, `tmux`, `mpd`, the Terminus font and, if the repository is enabled, `7zip-rar`.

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

```sh
konsolos-emulator          # game cores (see emulators.md)
konsolos-assistant install # Katip, the local language model: 1.1 GB
```

## Devices installed under the old name (pt35)

Commands, directories and service files used to be called `pt35-…`. On such a device the first install must be a full one. Settings are copied to the new names, and the old files stay in place so that the running session does not break:

```sh
sudo scripts/install.sh --no-deps        # installs the new names next to the old ones
sudo reboot
sudo scripts/install.sh --remove-old     # after logging in, removes the old files
```

If your own scripts use `PT35_…` environment variables, rename them to `KONSOLOS_…`.

## User settings

| File | Contents |
|---|---|
| `~/.config/konsolos/konsolos.conf` | `[display] off_after_minutes`: minutes until the idle screen turns off (0 = never); `[terminal]`: font, size, theme ([term/README.md](../term/README.md)); `[retro]`: motion and scaling ([retro/README.md](../retro/README.md)) |
| `~/.config/konsolos/apps.json` | Home screen tiles. Replaces the whole default list (`shell/data/apps.json`) if present; otherwise `/etc/konsolos/apps.json` is used |
| `~/.config/konsolos/retro/input.json` | Game buttons |
| `~/.config/konsolos/retro/cores.json` | Preferred core per system |
| `~/.ssh/config.d/konsolos.conf` | Servers saved by the SSH app |
