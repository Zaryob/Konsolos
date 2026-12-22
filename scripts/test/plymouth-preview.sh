#!/usr/bin/env bash
# Previews the konsolos Plymouth theme on a desktop Linux (or in Xvfb).
# Needs: plymouth, plymouth-x11, plymouth-label, xvfb (only with --xvfb), imagemagick
# Usage:
#   sudo -E scripts/test/plymouth-preview.sh            # opens a window in the running X session
#   sudo -E scripts/test/plymouth-preview.sh --xvfb     # runs without a screen, takes screenshots
#   sudo -E PREVIEW_MODES=shutdown scripts/test/plymouth-preview.sh --xvfb   # shutdown screen
# Trying both modes in a single run hangs the second plymouthd; run them separately.
# Screenshots: build/preview/plymouth-*.png
#
# Note: this checks the theme with the x11 renderer. It does not cover the device's drm
# renderer, the initramfs or the timing of the DPI screen at boot.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
out="$root/build/preview"
mkdir -p "$out"

if [[ $EUID -ne 0 ]]; then
  echo "plymouthd needs root: sudo -E $0 $*" >&2
  exit 1
fi

use_xvfb=0
[[ "${1:-}" == "--xvfb" ]] && use_xvfb=1

theme_dir=/usr/share/plymouth/themes/konsolos
rm -rf "$theme_dir"
cp -r "$root/plymouth/konsolos" "$theme_dir"
mkdir -p /etc/plymouth
conf=/etc/plymouth/plymouthd.conf
[[ -f "$conf" && ! -f "$conf.konsolos-yedek" ]] && cp "$conf" "$conf.konsolos-yedek"
printf '[Daemon]\nTheme=konsolos\nDeviceScale=1\n' > "$conf"

xvfb_pid=""
if [[ $use_xvfb -eq 1 ]]; then
  export DISPLAY=:77
  Xvfb :77 -screen 0 640x480x24 >/dev/null 2>&1 &
  xvfb_pid=$!
  sleep 1.5
fi

# plymouthd wants a tty; a fake pty is kept open.
pty_holder="$(mktemp)"
python3 -I -c '
import os, pty, sys, time
m, s = pty.openpty()
print(os.ttyname(s), flush=True)
time.sleep(3600)
' > "$pty_holder" &
pty_pid=$!
sleep 0.5
tty="$(head -1 "$pty_holder")"

cleanup() {
  timeout 3 plymouth --quit 2>/dev/null || true
  kill "$pty_pid" 2>/dev/null || true
  [[ -n "$xvfb_pid" ]] && kill "$xvfb_pid" 2>/dev/null || true
  rm -f "$pty_holder"
  if [[ -f "$conf.konsolos-yedek" ]]; then mv "$conf.konsolos-yedek" "$conf"; fi
}
trap cleanup EXIT

shot() {
  if [[ -n "${DISPLAY:-}" ]]; then
    import -window root "$out/plymouth-$1.png" && echo "screenshot: $out/plymouth-$1.png"
  fi
}

run_mode() {
  local mode="$1"
  pkill -x plymouthd 2>/dev/null || true
  rm -f /run/plymouth/pid 2>/dev/null || true
  sleep 1
  plymouthd --no-daemon --debug --debug-file="$out/plymouthd-$mode.log" \
    --mode="$mode" --tty="$tty" --graphical-boot --ignore-serial-consoles \
    --kernel-command-line="quiet splash plymouth.ignore-serial-consoles" &
  local pid=$!
  sleep 1
  timeout 5 plymouth --show-splash || echo "show-splash did not answer ($mode)"
  sleep 1.2
  shot "$mode-1"
  if [[ "$mode" == "boot" ]]; then
    plymouth display-message --text="waiting for the network"
    sleep 1.3
    shot "$mode-2"
    plymouth ask-for-password --prompt="Disk password" --command=/bin/true &
    sleep 1.2
    shot "$mode-parola"
  fi
  timeout 5 plymouth --quit || true
  sleep 0.5
  kill "$pid" 2>/dev/null || true
  wait "$pid" 2>/dev/null || true
}

for m in ${PREVIEW_MODES:-boot}; do run_mode "$m"; done
echo "Done. Logs: $out/plymouthd-*.log"
