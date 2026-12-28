#!/usr/bin/env bash
# Removes what scripts/install.sh installed and returns to Raspberry Pi OS's own login.
#   sudo scripts/uninstall.sh            # greetd off, LightDM on, Konsolos files deleted
#   sudo scripts/uninstall.sh --dry-run  # only prints
# The konsolos package is removed with apt: sudo apt remove konsolos
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
# Messages are English here; translations are in i18n/cli/*.po.
# shellcheck source=../system/lib/konsolos/i18n.sh
. "$root/system/lib/konsolos/i18n.sh"

dry=0
options=()
if [[ "${1:-}" == "--dry-run" ]]; then dry=1; options=(--dry-run); fi
if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "$(t "Root is needed: sudo %s" "$0")" >&2
  exit 1
fi
if [[ "$(dpkg-query -W -f='${Status}' konsolos 2>/dev/null || true)" == "install ok"* ]]; then
  echo "$(t "Konsolos is installed as a package. To remove it: sudo apt remove konsolos")" >&2
  exit 1
fi

say() { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }
run() { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }

"$root/system/bin/konsolos-setup" "${options[@]}" undo
# Also the files earlier versions put under /etc.
"$root/system/bin/konsolos-setup" "${options[@]}" migrate

say "$(t "Konsolos files")"
for f in kons konsolos-app-runner konsolos-assistant konsolos-emulator konsolos-greeter \
         konsolos-greeter-session konsolos-keyboard konsolos-retro konsolos-session konsolos-setup konsolos-shell \
         konsolos-ssh konsolos-term; do
  run rm -f "/usr/bin/$f"
done
# The assistant's model and build stay in the user's home (konsolos-assistant remove).
run rm -f /usr/lib/systemd/user/konsolos-assistant.service \
  /usr/lib/systemd/user/mpd.socket.d/konsolos.conf \
  /usr/lib/systemd/system/greetd.service.d/konsolos.conf \
  /usr/lib/systemd/system/getty@tty1.service.d/zz-konsolos.conf \
  /usr/lib/systemd/journald.conf.d/60-konsolos.conf \
  /usr/lib/tmpfiles.d/konsolos.conf /usr/lib/sysctl.d/90-konsolos-sysrq.conf \
  /usr/share/polkit-1/rules.d/60-konsolos.rules /etc/pam.d/konsolos-lock
# Logs already written stay in /var/log/journal.
run rm -f /usr/lib/konsolos/i18n.sh /usr/lib/konsolos/konsolos_link.py /usr/lib/konsolos/konsolos-package \
  /usr/lib/konsolos/konsolos-update-check /usr/lib/konsolos/protected-packages
run rm -rf /usr/share/konsolos

# Cores and user data stay; only empty folders are deleted.
for d in /usr/lib/konsolos/cores /usr/lib/konsolos; do
  if [[ -d $d ]]; then run rmdir --ignore-fail-on-non-empty "$d"; fi
done

run systemctl daemon-reload
if [[ -e /etc/apt/sources.list.d/tailscale.list ]]; then
  echo "$(t "The Tailscale repository stays: /etc/apt/sources.list.d/tailscale.list. The tailscale package was not removed.")"
fi
echo "$(t "No packages were removed.")"
echo "$(t "Removed. These were left in place, delete them by hand if you like: /etc/konsolos, /var/lib/konsolos-greeter, /var/lib/konsolos-themes, the game folder, ~/.local/share/konsolos, and the backups under /var/backups.")"
