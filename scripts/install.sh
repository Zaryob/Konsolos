#!/usr/bin/env bash
# Konsolos installer for Raspberry Pi OS (Trixie, Pi 5).
#
#   sudo scripts/install.sh --dry-run         # prints what it would do, changes nothing
#   sudo scripts/install.sh                   # installs packages, builds, puts files in place
#   sudo scripts/install.sh --enable          # also turns LightDM off and greetd on
#   sudo scripts/install.sh --only plymouth   # a single layer: plymouth | greeter | shell
#   sudo scripts/install.sh --tailscale       # adds Tailscale's repository and package (optional)
#   sudo scripts/install.sh --remove-old      # deletes old pt35 files; after a reboot and login
#
# The first install after the rename must be a full one (no --only): until greetd
# restarts, the running session uses pt35-greeter-session/pt35-session/pt35-shell,
# and pt35-shell needs /etc/pam.d/pt35-lock and /usr/bin/pt35-retro. That is why the
# first install deletes nothing: the new names go next to the old ones, settings are
# copied, and --remove-old cleans up later.
#
# Every system file it changes is first copied to /var/backups/konsolos/<time>/.
# To undo: sudo scripts/uninstall.sh
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"

# Messages are English here; translations are in i18n/cli/*.po.
# shellcheck source=../system/lib/konsolos/i18n.sh
. "$root/system/lib/konsolos/i18n.sh"
dry=0
enable_dm=0
deps=1
only="all"
clean_old=0
tailscale=0

usage() {
  echo "$(t "Usage: scripts/install.sh [options]

  --dry-run      Print what would be done, change nothing
  --enable       Turn LightDM off and greetd on
  --no-deps      Skip installing packages
  --only LAYER   A single layer: plymouth | greeter | shell
  --tailscale    Add Tailscale's own repository and install the tailscale package
                 (optional, because it means trusting a third-party repository)
  --remove-old   Delete old pt35 files (after a reboot and login)
  -h, --help     Show this text")"
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dry-run) dry=1 ;;
    --enable) enable_dm=1 ;;
    --no-deps) deps=0 ;;
    --only)
      if [[ $# -lt 2 ]]; then
        echo "$(t "--only needs the name of a layer")" >&2
        exit 2
      fi
      only="$2"
      shift
      ;;
    --tailscale) tailscale=1 ;;
    --remove-old|--eski-temizle) clean_old=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "$(t "Unknown option: %s" "$1")" >&2; exit 2 ;;
  esac
  shift
done

if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "$(t "Root is needed: sudo %s" "$0")" >&2
  exit 1
fi

boot="${KONSOLOS_BOOT:-/boot/firmware}"
[[ -d $boot ]] || boot=/boot
stamp="$(date +%Y%m%d-%H%M%S)"
backup="/var/backups/konsolos/$stamp"

say()  { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }
run()  { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }
want() { [[ $only == all || $only == "$1" ]]; }

build_pkgs=(cmake ninja-build g++ imagemagick fonts-jetbrains-mono fonts-inter
            qt6-base-dev qt6-declarative-dev qt6-wayland-dev qt6-wayland
            qt6-multimedia-dev libspeexdsp-dev libpam0g-dev libvterm-dev libdrm-dev libmpv-dev pkg-config qml6-module-qtquick-layouts
            qt6-tools-dev qt6-l10n-tools
            qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-shapes
            qml6-module-qtqml-workerscript qml6-module-qtwayland-compositor
            plymouth plymouth-label greetd
            qterminal mc btop whiptail curl unzip)
runtime_pkgs=(iputils-tracepath iperf3 sshfs fuse3 tmux fonts-terminus-otb mpd)

# Convert a sysfs connector name to Qt's eglfs_kms output name:
# card0-HDMI-A-1 -> HDMI1, card0-HDMI-B-1 -> HDMI1, card0-DPI-1 -> DPI1,
# card0-DP-1 -> DP1, card0-DSI-1 -> DSI1, card0-eDP-1 -> eDP1.
qt_output_name() {
  local name="${1#*-}"
  case "$name" in
    HDMI-A-*) name="HDMI${name#HDMI-A-}" ;;
    HDMI-B-*) name="HDMI${name#HDMI-B-}" ;;
    *-*) name="${name%-*}${name##*-}" ;;
  esac
  printf '%s\n' "$name"
}

backup_file() {
  local f="$1"
  [[ -e $f ]] || return 0
  run mkdir -p "$backup$(dirname "$f")"
  run cp -a "$f" "$backup$f"
}

# Adds parameters to the single line of cmdline.txt, without repeating any.
add_cmdline_params() {
  local file="$1"; shift
  local line
  line="$(head -1 "$file")"
  for p in "$@"; do
    if [[ " $line " != *" $p "* ]]; then line="$line $p"; fi
  done
  if [[ $dry -eq 1 ]]; then
    echo "+ $file -> $line"
  else
    printf '%s\n' "$line" > "$file"
  fi
}

# Adds missing lines to the end of config.txt, under [all].
add_config_lines() {
  local file="$1" src="$2" added=0
  while IFS= read -r l; do
    [[ -z $l || $l == \#* ]] && continue
    if ! grep -qxF "$l" "$file"; then
      if [[ $added -eq 0 ]]; then
        [[ $dry -eq 1 ]] || printf '\n[all]\n# konsolos\n' >> "$file"
        added=1
      fi
      echo "+ $file += $l"
      [[ $dry -eq 1 ]] || printf '%s\n' "$l" >> "$file"
    fi
  done < "$src"
}

# Traces of an old pt35 installation; any one of them means there is one.
old_markers=(
  /usr/bin/pt35-shell
  /usr/bin/pt35-greeter-session
  /usr/bin/pt35-session
  /etc/pt35
  /etc/pam.d/pt35-lock
  /usr/lib/pt35
  /usr/lib/tmpfiles.d/pt35.conf
  /etc/systemd/system/greetd.service.d/pt35.conf
  /usr/share/pt35
  /usr/share/plymouth/themes/pt35
  /var/lib/pt35-greeter
)

old_names_present() {
  local p
  for p in "${old_markers[@]}"; do
    [[ -e $p ]] && return 0
  done
  return 1
}

new_names_installed() {
  [[ -x /usr/bin/konsolos-greeter-session && -e /usr/bin/konsolos-session ]]
}

# Copies old pt35 settings to the new names; deletes no old file.
migrate_copy_old() {
  local f base user home group

  if [[ -d /etc/pt35 ]]; then
    run mkdir -p /etc/konsolos
    for f in /etc/pt35/*; do
      [[ -e $f ]] || continue
      base="$(basename "$f")"
      if [[ -e /etc/konsolos/$base ]]; then
        echo "$(t "  %s already exists, not copied" "/etc/konsolos/$base")"
      else
        run cp -a "$f" /etc/konsolos/
      fi
    done
  fi

  if [[ -d /var/lib/pt35-greeter ]]; then
    if [[ ! -d /var/lib/konsolos-greeter ]]; then
      if getent passwd _greetd >/dev/null 2>&1; then
        run install -d -m 0750 -o _greetd -g _greetd /var/lib/konsolos-greeter
      else
        run install -d -m 0750 /var/lib/konsolos-greeter
      fi
    fi
    run cp -an /var/lib/pt35-greeter/. /var/lib/konsolos-greeter/
  fi

  if [[ -d /usr/lib/pt35/cores ]]; then
    run install -d -m 0755 /usr/lib/konsolos/cores
    for f in /usr/lib/pt35/cores/*; do
      [[ -e $f ]] || continue
      base="$(basename "$f")"
      if [[ -e /usr/lib/konsolos/cores/$base ]]; then
        echo "$(t "  %s already exists, not copied" "/usr/lib/konsolos/cores/$base")"
      else
        run cp -a "$f" /usr/lib/konsolos/cores/
      fi
    done
  fi

  user="${SUDO_USER:-}"
  if [[ -n $user && $user != root ]] && getent passwd "$user" >/dev/null 2>&1; then
    home="$(getent passwd "$user" | cut -d: -f6)"
    group="$(id -gn "$user")"
    if [[ -n $home && -d $home ]]; then
      if [[ -d $home/.local/share/pt35 && ! -e $home/.local/share/konsolos ]]; then
        run cp -a "$home/.local/share/pt35" "$home/.local/share/konsolos"
      fi
      if [[ -d $home/.config/pt35 ]]; then
        [[ -d $home/.config/konsolos ]] || run install -d -m 0700 -o "$user" -g "$group" "$home/.config/konsolos"
        run cp -an "$home/.config/pt35/." "$home/.config/konsolos/"
      fi
    fi
  fi
}

# Compares the old and new greetd drop-ins and reports keys found in both.
check_greetd_dropins() {
  local old=/etc/systemd/system/greetd.service.d/pt35.conf
  local new="$root/system/systemd/greetd.service.d/konsolos.conf"
  local line key value
  [[ -f $old ]] || return 0
  echo "$(t "  The old drop-in is still there: %s" "$old")"
  while IFS= read -r line; do
    [[ $line =~ ^[[:space:]]*([A-Za-z]+)[[:space:]]*=(.*)$ ]] || continue
    key="${BASH_REMATCH[1]}"
    value="${BASH_REMATCH[2]}"
    if grep -qE "^[[:space:]]*${key}[[:space:]]*=" "$new"; then
      echo "$(t "  %s is in both drop-ins (%s); systemd uses the last value" "$key" "$value")"
    else
      echo "$(t "  %s is only in the old drop-in; it applies until greetd restarts" "$key=$value")"
    fi
  done < "$old"
}

# --remove-old: only deletes old pt35 files, installs nothing.
clean_old_files() {
  local problems=()
  local d comm ts epoch mtime theme base f user home p

  if [[ ! -x /usr/bin/konsolos-greeter-session ]]; then
    problems+=("$(t "%s is missing or not executable" /usr/bin/konsolos-greeter-session)")
  fi
  if [[ ! -e /usr/bin/konsolos-session ]]; then
    problems+=("$(t "%s is missing" /usr/bin/konsolos-session)")
  fi
  if [[ ! -e /usr/bin/konsolos-shell ]]; then
    problems+=("$(t "%s is missing" /usr/bin/konsolos-shell)")
  fi
  if [[ ! -e /etc/pam.d/konsolos-lock ]]; then
    problems+=("$(t "%s is missing" /etc/pam.d/konsolos-lock)")
  fi

  if [[ ! -f /etc/greetd/config.toml ]]; then
    problems+=("$(t "%s is missing" /etc/greetd/config.toml)")
  else
    if ! grep -q 'konsolos-greeter-session' /etc/greetd/config.toml; then
      problems+=("$(t "%s does not mention %s" /etc/greetd/config.toml konsolos-greeter-session)")
    fi
    if grep -q 'pt35' /etc/greetd/config.toml; then
      problems+=("$(t "%s still mentions %s" /etc/greetd/config.toml pt35)")
    fi
  fi

  # comm is cut to 15 characters ("pt35-greeter-se"); they all start with "pt35-".
  for d in /proc/[0-9]*; do
    [[ -r $d/comm ]] || continue
    comm=""
    read -r comm < "$d/comm" 2>/dev/null || continue
    if [[ $comm == pt35-* ]]; then
      problems+=("$(t "an old process is running: %s (pid %s)" "$comm" "${d#/proc/}")")
    fi
  done

  if command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet greetd.service 2>/dev/null; then
    ts="$(systemctl show -p ActiveEnterTimestamp --value greetd.service 2>/dev/null || true)"
    epoch=""
    if [[ -n $ts ]]; then
      epoch="$(date -d "$ts" +%s 2>/dev/null || true)"
    fi
    if [[ -n $epoch && -f /etc/greetd/config.toml ]]; then
      mtime="$(stat -c %Y /etc/greetd/config.toml 2>/dev/null || echo 0)"
      if (( epoch < mtime )); then
        problems+=("$(t "greetd has not restarted since /etc/greetd/config.toml changed; restart the device: sudo reboot")")
      fi
    fi
  fi

  if (( ${#problems[@]} > 0 )); then
    if [[ $dry -eq 1 ]]; then
      echo "$(t "WARNING: the old files cannot be deleted now:")" >&2
      for p in "${problems[@]}"; do echo "  - $p" >&2; done
      echo "$(t "WARNING: this is a dry run, so they are only listed.")" >&2
    else
      echo "$(t "The old pt35 files were not deleted:")" >&2
      for p in "${problems[@]}"; do echo "  - $p" >&2; done
      exit 1
    fi
  fi

  say "$(t "Old pt35 commands")"
  run rm -f /usr/bin/pt35-shell /usr/bin/pt35-retro /usr/bin/pt35-greeter \
            /usr/bin/pt35-greeter-session /usr/bin/pt35-session /usr/bin/pt35-term \
            /usr/bin/pt35-ssh /usr/bin/pt35-emulator

  say "$(t "Old pt35 configuration")"
  run rm -f /etc/pam.d/pt35-lock
  run rm -f /etc/sysctl.d/90-pt35-sysrq.conf
  run rm -f /etc/systemd/system/greetd.service.d/pt35.conf
  run rm -f /usr/lib/tmpfiles.d/pt35.conf

  # /etc/pt35: only files identical to those in /etc/konsolos are deleted.
  if [[ -d /etc/pt35 ]]; then
    say "$(t "%s (only files identical to those in %s)" /etc/pt35 /etc/konsolos)"
    for f in /etc/pt35/*; do
      [[ -f $f ]] || continue
      base="$(basename "$f")"
      if [[ -f /etc/konsolos/$base ]] && cmp -s "$f" "/etc/konsolos/$base"; then
        run rm -f "$f"
      else
        echo "$(t "  kept: %s (no konsolos counterpart, or a different one)" "$f")"
      fi
    done
    run rmdir --ignore-fail-on-non-empty /etc/pt35
  fi

  # /usr/lib/pt35/cores: the same rule.
  if [[ -d /usr/lib/pt35/cores ]]; then
    say "$(t "%s (only files identical to those in %s)" /usr/lib/pt35/cores /usr/lib/konsolos/cores)"
    for f in /usr/lib/pt35/cores/*; do
      [[ -f $f ]] || continue
      base="$(basename "$f")"
      if [[ -f /usr/lib/konsolos/cores/$base ]] && cmp -s "$f" "/usr/lib/konsolos/cores/$base"; then
        run rm -f "$f"
      else
        echo "$(t "  kept: %s" "$f")"
      fi
    done
    run rmdir --ignore-fail-on-non-empty /usr/lib/pt35/cores
    run rmdir --ignore-fail-on-non-empty /usr/lib/pt35
  fi

  say "$(t "Old data folders")"
  run rm -rf /usr/share/pt35
  run rm -rf /var/lib/pt35-greeter

  theme=""
  if [[ -f /etc/plymouth/plymouthd.conf ]]; then
    theme="$(awk -F= '/^[[:space:]]*Theme[[:space:]]*=/{gsub(/[[:space:]]/,"",$2); print $2; exit}' /etc/plymouth/plymouthd.conf)"
  fi
  if [[ $theme == pt35 ]]; then
    echo "$(t "  The Plymouth theme is still pt35; /usr/share/plymouth/themes/pt35 was not deleted")"
  else
    run rm -rf /usr/share/plymouth/themes/pt35
  fi

  if command -v systemctl >/dev/null 2>&1; then
    run systemctl daemon-reload
  fi

  echo
  echo "$(t "Not deleted (you can delete these by hand):")"
  echo "  /var/backups/pt35"
  user="${SUDO_USER:-}"
  home=""
  if [[ -n $user && $user != root ]] && getent passwd "$user" >/dev/null 2>&1; then
    home="$(getent passwd "$user" | cut -d: -f6)"
  fi
  if [[ -n $home ]]; then
    echo "  $home/.local/share/pt35"
    echo "  $home/.config/pt35"
    echo "  $home/.local/state/pt35"
  else
    echo "  ~/.local/share/pt35, ~/.config/pt35, ~/.local/state/pt35"
  fi

  say "$(t "Done")"
}

# ---------------------------------------------------------------------------
if [[ $clean_old -eq 1 ]]; then
  clean_old_files
  exit 0
fi

# Starting with --only on an old installation could lock the user out.
if [[ $only != all ]] && old_names_present && ! new_names_installed; then
  msg="$(t "There is an old pt35 installation, but the new files are not installed yet. The first install after the rename must be a full one: sudo scripts/install.sh --no-deps")"
  if [[ $dry -eq 1 ]]; then
    echo "$(t "WARNING: %s" "$msg")" >&2
  else
    echo "$msg" >&2
    exit 1
  fi
fi

if [[ -f /proc/device-tree/model ]]; then
  echo "$(t "Device: %s" "$(tr -d '\0' < /proc/device-tree/model)")"
fi
[[ $dry -eq 1 ]] && echo "$(t "(dry run: nothing will change)")"

# ---------------------------------------------------------------------------
if [[ $deps -eq 1 ]]; then
  say "$(t "Packages")"
  run apt-get update
  run env DEBIAN_FRONTEND=noninteractive apt-get install -y \
    "${build_pkgs[@]}" "${runtime_pkgs[@]}"

  # 7-Zip's RAR support, for multi-part game archives. It is in Debian's non-free
  # section; if that is off, the installation warns and goes on.
  if [[ -n "$(apt-cache policy 7zip-rar 2>/dev/null | awk '/Candidate:/ && $2 != "(none)" {print $2}')" ]]; then
    run env DEBIAN_FRONTEND=noninteractive apt-get install -y 7zip-rar
  else
    echo "$(t "WARNING: 7zip-rar not found; the non-free section is off in the apt sources.")" >&2
  fi

  if [[ $tailscale -eq 1 ]]; then
    say "$(t "Tailscale repository")"
    codename=""
    if [[ -r /etc/os-release ]]; then
      codename="$(awk -F= '$1 == "VERSION_CODENAME" { gsub(/"/, "", $2); print $2; exit }' /etc/os-release)"
    fi
    if [[ -z $codename ]]; then
      echo "$(t "WARNING: no VERSION_CODENAME in /etc/os-release; Tailscale was not installed")" >&2
    else
      run curl --proto '=https' --fail --silent --show-error \
        -o /usr/share/keyrings/tailscale-archive-keyring.gpg \
        "https://pkgs.tailscale.com/stable/debian/${codename}.noarmor.gpg"
      run chmod 0644 /usr/share/keyrings/tailscale-archive-keyring.gpg
      run curl --proto '=https' --fail --silent --show-error \
        -o /etc/apt/sources.list.d/tailscale.list \
        "https://pkgs.tailscale.com/stable/debian/${codename}.tailscale-keyring.list"
      run chmod 0644 /etc/apt/sources.list.d/tailscale.list
      run apt-get update
      run env DEBIAN_FRONTEND=noninteractive apt-get install -y tailscale
      echo "$(t "Tailscale is installed. To log in: sudo tailscale up")"
    fi
  fi
fi

# ---------------------------------------------------------------------------
# A full install copies old settings to the new names; old files are left alone.
if [[ $only == all ]] && old_names_present; then
  say "$(t "Moving from pt35 to konsolos (old files are not deleted)")"
  migrate_copy_old
fi

# ---------------------------------------------------------------------------
if want greeter || want shell; then
  say "$(t "Build")"
  run cmake -S "$root" -B "$root/build/release" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  run cmake --build "$root/build/release"
  run cmake --install "$root/build/release"
  run install -Dm755 "$root/system/bin/konsolos-term" /usr/bin/konsolos-term
  run install -Dm755 "$root/system/bin/konsolos-ssh" /usr/bin/konsolos-ssh
  run install -Dm755 "$root/system/bin/konsolos-emulator" /usr/bin/konsolos-emulator
  run install -Dm755 "$root/system/bin/konsolos-assistant" /usr/bin/konsolos-assistant
  run install -Dm755 "$root/system/bin/kons" /usr/bin/kons
  # Translations of the shell scripts.
  run install -Dm644 "$root/system/lib/konsolos/i18n.sh" /usr/lib/konsolos/i18n.sh
  for f in "$root"/i18n/cli/*.po; do
    run install -Dm644 "$f" "/usr/share/konsolos/i18n/cli/$(basename "$f")"
  done
  run install -Dm644 "$root/system/systemd/user/konsolos-assistant.service" \
    /usr/lib/systemd/user/konsolos-assistant.service
  run install -Dm644 "$root/system/systemd/user/mpd.socket.d/konsolos.conf" \
    /usr/lib/systemd/user/mpd.socket.d/konsolos.conf

  say "$(t "Retro cores")"
  retro_user="${SUDO_USER:-${USER:-root}}"
  retro_home="$(getent passwd "$retro_user" 2>/dev/null | cut -d: -f6 || true)"
  [[ -n ${retro_home:-} ]] || retro_home="${HOME:-/root}"

  core_dirs=(/usr/lib/konsolos/cores)
  deb_dirs=()
  for d in /usr/lib/*/libretro; do
    if [[ -d $d ]]; then
      deb_dirs+=("$d")
      core_dirs+=("$d")
    fi
  done
  core_dirs+=("$retro_home/.local/share/konsolos/retro/cores")

  retro_found=0
  for d in "${core_dirs[@]}"; do
    for f in "$d"/*_libretro.so; do
      if [[ ! -e $f ]]; then continue; fi
      retro_found=1
      info=""
      if [[ -f "${f%.so}.info" ]]; then
        info="${f%.so}.info"
      elif [[ -f "/usr/share/libretro/info/$(basename "${f%.so}").info" ]]; then
        info="/usr/share/libretro/info/$(basename "${f%.so}").info"
      fi
      if [[ -n $info ]]; then
        echo "  $f (.info: $info)"
      else
        echo "  $(t "%s (no .info)" "$f")"
      fi
    done
  done

  for d in "${deb_dirs[@]}"; do
    for f in "$d"/*_libretro.so; do
      if [[ ! -e $f ]]; then continue; fi
      if [[ ! -e "/usr/lib/konsolos/cores/$(basename "$f")" ]]; then
        echo "$(t "  konsolos-retro does not see this core: %s" "$f")"
        echo "    sudo ln -s \"$f\" /usr/lib/konsolos/cores/"
      fi
    done
  done

  if [[ $retro_found -eq 0 ]]; then
    echo "$(t "No cores found. Folders searched: %s." "${core_dirs[*]}")"
    echo "$(t "To install cores, run 'konsolos-emulator' as your own user (a menu, or 'konsolos-emulator install basic').")"
  fi

  # ~/Oyunlar is the folder's earlier name; it stays in use where it exists.
  games="$retro_home/Games"
  if [[ -d "$retro_home/Oyunlar" ]]; then games="$retro_home/Oyunlar"; fi
  if [[ ! -d $games ]]; then
    run install -d -o "$retro_user" -g "$(id -gn "$retro_user")" \
      "$games" "$games/"{nes,snes,gb,gbc,gba,md,psx}
  else
    echo "$(t "  %s already exists, left alone" "$games")"
  fi

  say "$(t "EGLFS display setup")"
  run mkdir -p /etc/konsolos
  if [[ -f /etc/konsolos/eglfs-kms.json ]]; then
    echo "$(t "  %s already exists, left alone" /etc/konsolos/eglfs-kms.json)"
  else
    drm_lines=""
    if [[ -d /sys/class/drm ]]; then
      drm_lines="$("$root/scripts/konsolos-find-drm.sh" 2>/dev/null || true)"
    fi

    chosen_line=""
    if [[ -n $drm_lines ]]; then
      chosen_line="$(printf '%s\n' "$drm_lines" | awk '$2 ~ /-DPI-/ {print; exit}')"
      if [[ -z $chosen_line ]]; then
        chosen_line="$(printf '%s\n' "$drm_lines" | head -n 1)"
      fi
    fi

    if [[ -n $chosen_line ]]; then
      read -r chosen_card chosen_conn <<< "$chosen_line"
      qt_name="$(qt_output_name "$chosen_conn")"
      echo "$(t "EGLFS output: %s (%s), 640x480" "$qt_name" "$chosen_conn")"

      card_short="${chosen_card#/dev/dri/}"
      others=()
      for entry in /sys/class/drm/"$card_short"-*; do
        if [[ ! -e $entry ]]; then continue; fi
        base="$(basename "$entry")"
        if [[ $base == *Writeback-* ]]; then continue; fi
        if [[ $base == "$chosen_conn" ]]; then continue; fi
        others+=("$base")
      done

      json="$(
        printf '{\n'
        printf '  "device": "%s",\n' "$chosen_card"
        printf '  "hwcursor": false,\n'
        printf '  "pbuffers": true,\n'
        printf '  "outputs": [\n'
        printf '    { "name": "%s", "mode": "640x480" }' "$qt_name"
        for o in "${others[@]}"; do
          printf ',\n    { "name": "%s", "mode": "off" }' "$(qt_output_name "$o")"
        done
        printf '\n  ]\n}\n'
      )"

      if [[ $dry -eq 1 ]]; then
        echo "+ /etc/konsolos/eglfs-kms.json:"
        printf '%s\n' "$json"
      else
        printf '%s\n' "$json" > /etc/konsolos/eglfs-kms.json
        echo "$(t "+ wrote %s" /etc/konsolos/eglfs-kms.json)"
      fi
    else
      echo "$(t "WARNING: no connected display found, so a template is installed as /etc/konsolos/eglfs-kms.json. The template assumes DPI1 and may switch off the other outputs of this device (black screen). Check the connected output by hand: %s" "$root/scripts/konsolos-find-drm.sh")" >&2
      run install -Dm644 "$root/system/eglfs/eglfs-kms.json" /etc/konsolos/eglfs-kms.json
    fi
  fi
fi

# ---------------------------------------------------------------------------
if want plymouth; then
  say "$(t "Plymouth theme")"
  run rm -rf /usr/share/plymouth/themes/konsolos
  run cp -R "$root/plymouth/konsolos" /usr/share/plymouth/themes/konsolos
  # The theme cannot read the system language, so its texts are filled in here.
  theme_script=/usr/share/plymouth/themes/konsolos/konsolos.script
  run sed -i \
    -e "s|^labels\.shutdown = .*|labels.shutdown = \"$(t "shutting down…")\";|" \
    -e "s|^labels\.reboot = .*|labels.reboot = \"$(t "restarting…")\";|" \
    -e "s|^labels\.update = .*|labels.update = \"$(t "installing updates…")\";|" \
    -e "s|^labels\.boot = .*|labels.boot = \"$(t "starting…")\";|" "$theme_script"
  if command -v plymouth-set-default-theme >/dev/null 2>&1; then
    run plymouth-set-default-theme konsolos
  else
    backup_file /etc/plymouth/plymouthd.conf
    echo "+ /etc/plymouth/plymouthd.conf -> Theme=konsolos"
    [[ $dry -eq 1 ]] || { mkdir -p /etc/plymouth; printf '[Daemon]\nTheme=konsolos\n' > /etc/plymouth/plymouthd.conf; }
  fi

  say "$(t "Boot settings (%s)" "$boot")"
  backup_file "$boot/cmdline.txt"
  backup_file "$boot/config.txt"
  if [[ -f $boot/cmdline.txt ]]; then
    # shellcheck disable=SC2046
    add_cmdline_params "$boot/cmdline.txt" $(cat "$root/system/boot/cmdline.append")
  else
    echo "$(t "WARNING: %s is missing; the kernel parameters were not added" "$boot/cmdline.txt")"
  fi
  if [[ -d $boot/overlays && ! -f $boot/overlays/waveshare-35dpi-5b.dtbo ]]; then
    echo "$(t "WARNING: %s is missing. The screen does not come on until it is copied from Waveshare's 3.5HDMI_E_DTBO package." "$boot/overlays/waveshare-35dpi-5b.dtbo")"
  fi
  if [[ -f $boot/config.txt ]]; then
    add_config_lines "$boot/config.txt" "$root/system/boot/config.txt.append"
  fi
  if command -v update-initramfs >/dev/null 2>&1; then
    run update-initramfs -u
  fi
fi

# ---------------------------------------------------------------------------
if want greeter; then
  say "$(t "greetd and the login screen")"
  backup_file /etc/greetd/config.toml
  run install -Dm644 "$root/system/greetd/config.toml" /etc/greetd/config.toml
  run install -Dm755 "$root/system/bin/konsolos-greeter-session" /usr/bin/konsolos-greeter-session
  run install -Dm644 "$root/system/systemd/greetd.service.d/konsolos.conf" /etc/systemd/system/greetd.service.d/konsolos.conf
  check_greetd_dropins
  run install -Dm644 "$root/system/tmpfiles/konsolos.conf" /usr/lib/tmpfiles.d/konsolos.conf
  run systemd-tmpfiles --create /usr/lib/tmpfiles.d/konsolos.conf
  run install -Dm644 "$root/system/sysctl/90-konsolos-sysrq.conf" /etc/sysctl.d/90-konsolos-sysrq.conf
  run sysctl -p /etc/sysctl.d/90-konsolos-sysrq.conf
  # logind already gives access to the display and input; the groups are a fallback.
  if getent passwd _greetd >/dev/null; then
    run usermod -aG video,render,input _greetd
  fi
  run systemctl daemon-reload
fi

if want shell; then
  say "$(t "Session")"
  run install -Dm755 "$root/system/bin/konsolos-session" /usr/bin/konsolos-session
  run install -Dm644 "$root/system/pam.d/konsolos-lock" /etc/pam.d/konsolos-lock
  if [[ -d /etc/polkit-1/rules.d ]]; then
    run install -m644 -o root -g root "$root/system/polkit/60-konsolos.rules" \
      /etc/polkit-1/rules.d/60-konsolos.rules
  else
    echo "$(t "WARNING: %s is missing; the polkit rule was not installed" /etc/polkit-1/rules.d)" >&2
  fi

  # Persistent journal, so the cause of an unexpected shutdown can be seen later.
  run install -Dm644 "$root/system/journald/60-konsolos.conf" /etc/systemd/journald.conf.d/60-konsolos.conf
  run install -d -m 2755 -g systemd-journal /var/log/journal
  run systemctl restart systemd-journald
  run journalctl --flush
fi

# ---------------------------------------------------------------------------
if [[ $enable_dm -eq 1 ]]; then
  say "$(t "Display manager: LightDM -> greetd")"

  # Check that everything a login needs is in place before switching to greetd.
  # If anything is missing LightDM is left alone, or the device could end up without a login.
  dm_missing=()
  greetd_units=0
  if command -v systemctl >/dev/null 2>&1; then
    greetd_units="$(systemctl list-unit-files greetd.service 2>/dev/null || true)"
    if [[ $greetd_units == *greetd.service* ]]; then greetd_units=1; else greetd_units=0; fi
  fi
  if [[ $greetd_units -eq 0 && ( -f /lib/systemd/system/greetd.service || -f /usr/lib/systemd/system/greetd.service ) ]]; then
    greetd_units=1
  fi
  if [[ $greetd_units -eq 0 ]]; then dm_missing+=("greetd.service"); fi
  if [[ ! -x /usr/bin/konsolos-greeter ]]; then dm_missing+=("/usr/bin/konsolos-greeter"); fi
  if [[ ! -x /usr/bin/konsolos-greeter-session ]]; then dm_missing+=("konsolos-greeter-session (/usr/bin/konsolos-greeter-session)"); fi
  if [[ ! -x /usr/bin/konsolos-session ]]; then dm_missing+=("konsolos-session (/usr/bin/konsolos-session)"); fi
  if [[ ! -x /usr/bin/konsolos-shell ]]; then dm_missing+=("konsolos-shell (/usr/bin/konsolos-shell)"); fi
  if [[ ! -f /etc/pam.d/konsolos-lock ]]; then dm_missing+=("/etc/pam.d/konsolos-lock"); fi
  if [[ ! -f /etc/greetd/config.toml ]] || ! grep -q 'konsolos-greeter-session' /etc/greetd/config.toml; then
    dm_missing+=("$(t "%s (must mention %s)" /etc/greetd/config.toml konsolos-greeter-session)")
  fi

  if [[ $dry -eq 1 ]]; then
    echo "$(t "(dry run) Would check:")"
    echo "  greetd.service"
    echo "  /usr/bin/konsolos-greeter"
    echo "  konsolos-greeter-session (/usr/bin/konsolos-greeter-session)"
    echo "  konsolos-session (/usr/bin/konsolos-session)"
    echo "  konsolos-shell (/usr/bin/konsolos-shell)"
    echo "  /etc/pam.d/konsolos-lock"
    echo "  /etc/greetd/config.toml (konsolos-greeter-session)"
    if (( ${#dm_missing[@]} > 0 )); then
      echo "$(t "(dry run) These seem to be missing; a real run would stop here:")"
      for e in "${dm_missing[@]}"; do echo "  - $e"; done
    fi
  elif (( ${#dm_missing[@]} > 0 )); then
    echo "$(t "Missing:")" >&2
    for e in "${dm_missing[@]}"; do echo "  - $e" >&2; done
    echo "$(t "The display manager was not changed.")" >&2
    exit 1
  fi

  backup_file /etc/systemd/system/display-manager.service
  # Enable greetd first; if that fails, stop without touching LightDM.
  if ! run systemctl enable greetd.service; then
    echo "$(t "greetd.service could not be enabled; LightDM stays on and the display manager was not changed.")" >&2
    exit 1
  fi
  if systemctl list-unit-files lightdm.service >/dev/null 2>&1; then
    run systemctl disable lightdm.service || true
  fi
  echo "$(t "The Konsolos login screen will appear after a restart. To undo: sudo scripts/uninstall.sh")"
else
  echo
  echo "$(t "The display manager was not changed. To try Konsolos:")"
  echo "  sudo systemctl stop lightdm && sudo systemctl start greetd"
  echo "$(t "To make it permanent: sudo %s --enable --no-deps" "$0")"
fi

say "$(t "Runtime tools")"
runtime_missing=()
for p in "${runtime_pkgs[@]}"; do
  if [[ "$(dpkg-query -W -f='${Status}' "$p" 2>/dev/null || true)" != "install ok installed" ]]; then
    runtime_missing+=("$p")
  fi
done
if (( ${#runtime_missing[@]} > 0 )); then
  for p in "${runtime_missing[@]}"; do
    echo "$(t "Missing runtime package: %s" "$p")"
  done
else
  echo "$(t "All runtime packages are installed.")"
fi

[[ -d $backup ]] && echo "$(t "Backups: %s" "$backup")"
if old_names_present; then
  echo
  echo "$(t "The old pt35 files are still there. After restarting the device and logging in: sudo scripts/install.sh --remove-old")"
fi
say "$(t "Done")"
