#!/usr/bin/env bash
# Builds Konsolos from this source tree and installs it on Raspberry Pi OS (Trixie, Pi 5).
# Devices that only use Konsolos install the package instead, see docs/installation.md.
#
#   sudo scripts/install.sh --dry-run         # prints what it would do, changes nothing
#   sudo scripts/install.sh                   # installs packages, builds, puts files in place
#   sudo scripts/install.sh --enable          # also turns LightDM off and greetd on
#   sudo scripts/install.sh --only plymouth   # a single layer: plymouth | greeter | shell
#   sudo scripts/install.sh --tailscale       # adds Tailscale's repository and package (optional)
#
# Every system file it changes is first copied to /var/backups/konsolos/<time>/.
# To undo: sudo scripts/uninstall.sh
# What the device itself needs (display, boot screen, login) is done by konsolos-setup.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"

# Messages are English here; translations are in i18n/cli/*.po.
# shellcheck source=../system/lib/konsolos/i18n.sh
. "$root/system/lib/konsolos/i18n.sh"
dry=0
enable_dm=0
deps=1
only="all"
tailscale=0

usage() {
  echo "$(t "Usage: scripts/install.sh [options]

  --dry-run      Print what would be done, change nothing
  --enable       Turn LightDM off and greetd on
  --no-deps      Skip installing packages
  --only LAYER   A single layer: plymouth | greeter | shell
  --tailscale    Add Tailscale's own repository and install the tailscale package
                 (optional, because it means trusting a third-party repository)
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
    -h|--help) usage; exit 0 ;;
    *) echo "$(t "Unknown option: %s" "$1")" >&2; exit 2 ;;
  esac
  shift
done

if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "$(t "Root is needed: sudo %s" "$0")" >&2
  exit 1
fi

say()  { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }
run()  { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }
want() { [[ $only == all || $only == "$1" ]]; }

# One package per line in these lists; the .deb uses them too.
package_list() { grep -hE '^[a-z0-9]' "$@"; }
mapfile -t build_pkgs < <(package_list "$root/packaging/build-depends.txt" "$root/packaging/recommends.txt")
mapfile -t runtime_pkgs < <(package_list "$root/packaging/depends.txt")

setup() {
  local options=()
  if [[ $dry -eq 1 ]]; then options=(--dry-run); fi
  "$root/system/bin/konsolos-setup" "${options[@]}" "$@"
}

# ---------------------------------------------------------------------------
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
if want greeter || want shell; then
  say "$(t "Build")"
  run cmake -S "$root" -B "$root/build/release" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  run cmake --build "$root/build/release"
  run cmake --install "$root/build/release"
  if [[ "$(dpkg-query -W -f='${Status}' konsolos 2>/dev/null || true)" == "install ok"* ]]; then
    echo "$(t "WARNING: the konsolos package is installed. This build replaces its files until the next update.")" >&2
  fi
  setup migrate
  setup refresh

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
    echo "$(t "To install cores, press 6 on the home screen (Retro console), or run 'konsolos-emulator' as your own user.")"
  fi

  setup games
  setup display
fi

# ---------------------------------------------------------------------------
if want plymouth; then
  setup boot
fi

# ---------------------------------------------------------------------------
if [[ $enable_dm -eq 1 ]]; then
  setup enable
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

say "$(t "Done")"
