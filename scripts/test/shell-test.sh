#!/usr/bin/env bash
# Kabuğu Xvfb içinde pencere olarak açar, gerçek bir Wayland istemcisi (foot)
# başlatır ve kısayolları dener. Terminal olarak bulunan ilk uygulama kullanılır
# (qterminal, yoksa weston-terminal). Ekran görüntüleri: build/preview/shell-*.png
# Gerekenler: xvfb, xdotool, imagemagick, weston (weston-terminal için) ya da qterminal, derlenmiş build/cmake/shell/pt35-shell
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
bin="${SHELL_BIN:-$root/build/cmake/shell/pt35-shell}"
out="$root/build/preview"
mkdir -p "$out"
tmp="$(mktemp -d)"

export DISPLAY=:79
Xvfb :79 -screen 0 640x480x24 >/dev/null 2>&1 &
xvfb=$!
cleanup() { kill "${shell_pid:-}" "$xvfb" 2>/dev/null || true; pkill -f weston-terminal 2>/dev/null || true; rm -rf "$tmp"; }
trap cleanup EXIT
sleep 1.5

export XDG_RUNTIME_DIR="$tmp/run"
mkdir -m 700 "$XDG_RUNTIME_DIR"
PT35_APPS="$root/shell/data/apps.json" QT_QPA_PLATFORM=xcb \
  PATH="$root/system/bin:$PATH" "$bin" --window > "$out/shell.log" 2>&1 &
shell_pid=$!
sleep 3

xdotool mousemove 320 300
win="$(xdotool search --onlyvisible --pid "$shell_pid" | head -1)"
xdotool windowfocus "$win" 2>/dev/null || true
import -window root "$out/shell-1-ana-ekran.png"

ls "$XDG_RUNTIME_DIR"/pt35-0 >/dev/null && echo "Wayland soketi açık: \$XDG_RUNTIME_DIR/pt35-0"

xdotool key 1           # Terminal (pt35-term)
sleep 3
import -window root "$out/shell-2-terminal.png"
xdotool type --delay 30 "uname -sm; echo pt35"
xdotool key Return
sleep 1
import -window root "$out/shell-3-komut.png"

xdotool key ctrl+alt+h  # ana ekran
sleep 0.8
import -window root "$out/shell-4-geri.png"

xdotool key Pause       # START: hızlı ayarlar
sleep 0.8
import -window root "$out/shell-5-hizli-ayarlar.png"
xdotool key Escape
sleep 0.5

xdotool key Print       # SELECT: konsol modu
sleep 0.8
import -window root "$out/shell-6-konsol.png"
xdotool key b
sleep 0.5

echo "--- kabuk günlüğü ---"
grep -v -E 'XDG_RUNTIME_DIR|^$' "$out/shell.log" | tail -20 || true
kill -0 "$shell_pid" && echo "SONUÇ: kabuk ayakta, görüntüler $out içinde"
