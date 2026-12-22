#!/usr/bin/env bash
# Removes Konsolos and returns to Raspberry Pi OS's own login.
#   sudo scripts/uninstall.sh            # greetd off, LightDM on, Konsolos files deleted
#   sudo scripts/uninstall.sh --dry-run  # only prints
#
# Removes both the old pt35 names and the new konsolos ones, so mixed installs work too.
# cmdline.txt and config.txt are not restored from the oldest backup: the card may have
# been cloned (root=PARTUUID could point to the old one) or config.txt changed since.
# Instead, only the parameters and lines that scripts/install.sh added are taken out of
# the current files; those also present in the oldest backup were not ours and stay.
# The greetd settings are restored from the oldest backup: /var/backups/pt35 first,
# then /var/backups/konsolos.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
# Messages are English here; translations are in i18n/cli/*.po.
# shellcheck source=../system/lib/konsolos/i18n.sh
. "$root/system/lib/konsolos/i18n.sh"
export LC_ALL=C   # after the language has been read

dry=0
[[ "${1:-}" == "--dry-run" ]] && dry=1
if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "$(t "Root is needed: sudo %s" "$0")" >&2
  exit 1
fi

say() { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }
run() { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }

boot="${KONSOLOS_BOOT:-/boot/firmware}"
[[ -d $boot ]] || boot=/boot

# scripts/install.sh adds the parameters in system/boot/cmdline.append to cmdline.txt and
# the lines in system/boot/config.txt.append to config.txt. The lists are read from there;
# the ones below are used if the files are gone.
install_cmdline_params=(quiet splash plymouth.ignore-serial-consoles logo.nologo vt.global_cursor_default=0)
install_config_lines=(disable_splash=1)
if [[ -f $root/system/boot/cmdline.append ]]; then
  mapfile -t install_cmdline_params < <(tr -s '[:space:]' '\n' < "$root/system/boot/cmdline.append" | grep -v '^$' || true)
fi
if [[ -f $root/system/boot/config.txt.append ]]; then
  # Hardware lines (dtoverlay, dtparam) stay: the screen does not come on without them.
  mapfile -t install_config_lines < <(grep -vE '^(#|$|dtoverlay=|dtparam=)' "$root/system/boot/config.txt.append" || true)
fi

# The oldest subfolder (first by name) of a backup root.
oldest_backup() {
  local dir
  for dir in "$1"/*; do
    if [[ -d $dir ]]; then
      printf '%s\n' "$dir"
      return 0
    fi
  done
  return 1
}

# Prints the path of the oldest backup of a file (pt35 first, then konsolos).
oldest_file() {
  local f="$1" r src
  for r in /var/backups/pt35 /var/backups/konsolos; do
    [[ -d $r ]] || continue
    src="$(oldest_backup "$r")" || continue
    if [[ -e "$src$f" ]]; then
      printf '%s\n' "$src$f"
      return 0
    fi
  done
  return 1
}

# Takes only the parameters added by install.sh out of cmdline.txt. A parameter found in
# the oldest backup is not ours and stays. The result is still one line; if it is empty
# or has no root=, the file is not touched.
remove_cmdline_added() {
  local file="$1" oldest="${2:-}"
  local line oldest_line="" tok p out=() skip new tmp
  [[ -f $file ]] || return 0
  line="$(head -1 "$file")"
  if [[ -z $line ]]; then echo "$(t "WARNING: %s is empty, left alone" "$file")" >&2; return 0; fi
  if [[ -n $oldest && -e $oldest ]]; then oldest_line="$(head -1 "$oldest")"; fi
  for tok in $line; do
    skip=0
    for p in "${install_cmdline_params[@]}"; do
      if [[ $tok == "$p" ]]; then
        if [[ -n $oldest_line && " $oldest_line " == *" $p "* ]]; then
          skip=0
        else
          skip=1
        fi
        break
      fi
    done
    if (( skip == 0 )); then out+=("$tok"); fi
  done
  new="${out[*]}"
  if [[ -z $new || " $new " != *" root="* ]]; then
    echo "$(t "WARNING: the new contents of %s would be invalid (empty or without root=); the file was not changed" "$file")" >&2
    return 0
  fi
  if [[ "$new" == "$line" ]]; then
    echo "$(t "  %s: no parameters to take out" "$file")"
    return 0
  fi
  if [[ $dry -eq 1 ]]; then
    echo "+ $file -> $new"
    return 0
  fi
  tmp="$(mktemp "$(dirname "$file")/.konsolos-cmdline.XXXXXX")"
  printf '%s\n' "$new" > "$tmp"
  chmod --reference="$file" "$tmp" 2>/dev/null || true
  mv "$tmp" "$file"
}

# Takes only the lines added by install.sh out of config.txt. A line found in the oldest
# backup is not ours and stays.
remove_config_added() {
  local file="$1" oldest="${2:-}"
  local oldest_content="" l cand skip removed=0 tmp=""
  [[ -f $file ]] || return 0
  if [[ -n $oldest && -e $oldest ]]; then oldest_content="$(cat "$oldest")"; fi
  if [[ $dry -eq 0 ]]; then
    tmp="$(mktemp "$(dirname "$file")/.konsolos-config.XXXXXX")"
  fi
  while IFS= read -r l; do
    skip=0
    for cand in "${install_config_lines[@]}"; do
      if [[ $l == "$cand" ]]; then
        if [[ -n $oldest_content ]] && printf '%s\n' "$oldest_content" | grep -xF -- "$cand" >/dev/null; then
          skip=0
        else
          skip=1
        fi
        break
      fi
    done
    if (( skip )); then
      removed=1
      if [[ $dry -eq 1 ]]; then echo "- $file: $l"; fi
    else
      if [[ $dry -eq 0 ]]; then printf '%s\n' "$l" >> "$tmp"; fi
    fi
  done < "$file"
  if (( removed == 0 )); then
    echo "$(t "  %s: no lines to take out" "$file")"
    if [[ $dry -eq 0 && -n $tmp ]]; then rm -f "$tmp"; fi
    return 0
  fi
  if [[ $dry -eq 1 ]]; then return 0; fi
  chmod --reference="$file" "$tmp" 2>/dev/null || true
  mv "$tmp" "$file"
}

say "$(t "Services")"
if command -v systemctl >/dev/null 2>&1; then
  has_lightdm=0
  if [[ -f /lib/systemd/system/lightdm.service || -f /usr/lib/systemd/system/lightdm.service ]]; then
    has_lightdm=1
  elif systemctl list-unit-files lightdm.service 2>/dev/null | grep '^lightdm\.service' >/dev/null; then
    has_lightdm=1
  fi
  if [[ $has_lightdm -eq 1 ]]; then
    # Enable LightDM first; if that fails, keep greetd so the device still has a login.
    if run systemctl enable lightdm.service; then
      run systemctl disable greetd.service || true
    else
      echo "$(t "WARNING: lightdm.service could not be enabled; greetd was left on so the device still has a login.")" >&2
    fi
  else
    echo "$(t "WARNING: there is no lightdm.service; greetd was left on so the device still has a login.")" >&2
  fi
fi

say "$(t "Restoring from backup")"

# Keep the current files first, then change only what is needed.
now="$(date +%Y%m%d-%H%M%S)"
save="/var/backups/konsolos/uninstall-$now"
for f in "$boot/cmdline.txt" "$boot/config.txt" /etc/greetd/config.toml; do
  [[ -e $f ]] || continue
  run mkdir -p "$save$(dirname "$f")"
  run cp -a "$f" "$save$f"
done
echo "$(t "  copies from before the removal: %s" "$save")"

# cmdline.txt: take out only what install.sh added.
old_cmdline="$(oldest_file "$boot/cmdline.txt" || true)"
remove_cmdline_added "$boot/cmdline.txt" "$old_cmdline"

# config.txt: take out only what install.sh added.
old_config="$(oldest_file "$boot/config.txt" || true)"
remove_config_added "$boot/config.txt" "$old_config"

# The greetd settings come back from the oldest backup.
old_greetd="$(oldest_file /etc/greetd/config.toml || true)"
if [[ -n $old_greetd ]]; then
  run cp -a "$old_greetd" /etc/greetd/config.toml
fi

say "$(t "Konsolos and pt35 files")"
run rm -f /etc/systemd/system/greetd.service.d/konsolos.conf
run rm -f /etc/systemd/system/greetd.service.d/pt35.conf
run rm -f /etc/sysctl.d/90-konsolos-sysrq.conf
run rm -f /etc/sysctl.d/90-pt35-sysrq.conf
run rm -f /etc/pam.d/konsolos-lock
run rm -f /etc/pam.d/pt35-lock
run rm -f /usr/lib/tmpfiles.d/konsolos.conf
run rm -f /usr/lib/tmpfiles.d/pt35.conf
run rm -f /etc/polkit-1/rules.d/60-konsolos.rules
# The journal setting goes; logs already written stay in /var/log/journal.
run rm -f /etc/systemd/journald.conf.d/60-konsolos.conf

run rm -f /usr/bin/konsolos-greeter /usr/bin/konsolos-shell /usr/bin/konsolos-session \
          /usr/bin/konsolos-greeter-session /usr/bin/konsolos-term /usr/bin/konsolos-ssh \
          /usr/bin/konsolos-emulator /usr/bin/konsolos-retro /usr/bin/konsolos-assistant \
          /usr/bin/kons /usr/bin/konsolos-app-runner
# The assistant's model and build stay in the user's home (konsolos-assistant remove).
run rm -f /usr/lib/systemd/user/konsolos-assistant.service
run rm -f /usr/lib/systemd/user/mpd.socket.d/konsolos.conf
run rm -f /usr/bin/pt35-greeter /usr/bin/pt35-shell /usr/bin/pt35-session \
          /usr/bin/pt35-greeter-session /usr/bin/pt35-term /usr/bin/pt35-ssh \
          /usr/bin/pt35-emulator /usr/bin/pt35-retro

run rm -f /usr/lib/konsolos/i18n.sh
run rm -rf /usr/share/konsolos
run rm -rf /usr/share/pt35
run rm -rf /usr/share/plymouth/themes/konsolos
run rm -rf /usr/share/plymouth/themes/pt35

# Cores and user data stay; only empty folders are deleted.
for d in /usr/lib/konsolos/cores /usr/lib/konsolos /usr/lib/pt35/cores /usr/lib/pt35; do
  if [[ -d $d ]]; then run rmdir --ignore-fail-on-non-empty "$d"; fi
done

if command -v plymouth-set-default-theme >/dev/null 2>&1; then
  # Raspberry Pi OS's own theme is "pix"; otherwise go back to the default.
  if [[ -d /usr/share/plymouth/themes/pix ]]; then
    run plymouth-set-default-theme pix
  else
    run plymouth-set-default-theme --reset
  fi
  command -v update-initramfs >/dev/null 2>&1 && run update-initramfs -u
fi
run systemctl daemon-reload
if [[ -e /etc/apt/sources.list.d/tailscale.list ]]; then
  echo "$(t "The Tailscale repository stays: /etc/apt/sources.list.d/tailscale.list. The tailscale package was not removed.")"
fi
echo "$(t "No packages were removed.")"
echo "$(t "Removed. These were left in place, delete them by hand if you like: /etc/konsolos, /var/lib/konsolos-greeter, the game folder, ~/.local/share/konsolos, any pt35 folders in the same places, and the backups under /var/backups.")"
