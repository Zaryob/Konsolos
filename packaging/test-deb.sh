#!/usr/bin/env bash
# Installs the package, starts the programs and removes it again. Changes the system it
# runs on: only for a container that is thrown away.
#
#   packaging/test-deb.sh <package.deb>
set -euo pipefail

deb="$(readlink -f "$1")"
if [[ -f /proc/device-tree/model ]] && ! systemd-detect-virt --container --quiet 2>/dev/null; then
  echo "This looks like a device, not a container; nothing was done." >&2
  exit 1
fi
fail() { echo "FAILED: $*" >&2; exit 1; }

export DEBIAN_FRONTEND=noninteractive
apt-get install -y --no-install-recommends "$deb"
dpkg --verify konsolos || fail "files differ from the package"
[[ -L /usr/lib/systemd/system/timers.target.wants/konsolos-update-check.timer ]] || fail "timer is off"
# What "apt update" would read; indextargets lists only what was read already.
[[ "$(apt-get --print-uris update)" == *github.com/Zaryob/Konsolos/releases/* ]] || fail "the apt source is not read"

# The programs find their libraries and QML modules with nothing but the package's own
# dependencies. They run until they are stopped.
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software XDG_RUNTIME_DIR HOME
XDG_RUNTIME_DIR="$(mktemp -d)"
HOME="$(mktemp -d)"
for program in "konsolos-shell --window" konsolos-retro; do
  log="$HOME/log"
  # shellcheck disable=SC2086
  timeout 8 $program > "$log" 2>&1 && code=0 || code=$?
  if [[ $code -ne 124 ]] || grep -qE 'is not installed|not a type|failed to load|cannot open shared' "$log"; then
    cat "$log"
    fail "$program (exit code $code)"
  fi
  echo "$program: runs"
done

apt-get remove -y konsolos
[[ ! -e /usr/bin/konsolos-shell && ! -e /usr/share/konsolos ]] || fail "files were left behind"
echo "OK"
