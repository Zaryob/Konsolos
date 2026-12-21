#!/usr/bin/env bash
# konsolos Plymouth temasını bir masaüstü Linux'ta (veya Xvfb içinde) önizler.
# Gerekenler: plymouth, plymouth-x11, plymouth-label, xvfb (yalnızca --xvfb ile), imagemagick
# Kullanım:
#   sudo -E scripts/test/plymouth-preview.sh            # açık X oturumunda pencere açar
#   sudo -E scripts/test/plymouth-preview.sh --xvfb     # ekransız çalışır, ekran görüntüsü alır
#   sudo -E PREVIEW_MODES=shutdown scripts/test/plymouth-preview.sh --xvfb   # kapanış ekranı
# İki kipi tek çalıştırmada art arda denemek ikinci plymouthd'yi takıyor; ayrı çalıştır.
# Ekran görüntüleri: build/preview/plymouth-*.png
#
# Not: Bu, temayı x11 çizicisiyle denetler. Cihazdaki drm çizicisini,
# initramfs'i ve DPI ekranın açılış zamanlamasını sınamaz.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
out="$root/build/preview"
mkdir -p "$out"

if [[ $EUID -ne 0 ]]; then
  echo "plymouthd root ister: sudo -E $0 $*" >&2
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

# plymouthd bir tty ister; sahte bir pty açık tutuluyor.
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
    import -window root "$out/plymouth-$1.png" && echo "görüntü: $out/plymouth-$1.png"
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
  timeout 5 plymouth --show-splash || echo "show-splash yanıt vermedi ($mode)"
  sleep 1.2
  shot "$mode-1"
  if [[ "$mode" == "boot" ]]; then
    plymouth display-message --text="ağ bekleniyor"
    sleep 1.3
    shot "$mode-2"
    plymouth ask-for-password --prompt="Disk parolası" --command=/bin/true &
    sleep 1.2
    shot "$mode-parola"
  fi
  timeout 5 plymouth --quit || true
  sleep 0.5
  kill "$pid" 2>/dev/null || true
  wait "$pid" 2>/dev/null || true
}

for m in ${PREVIEW_MODES:-boot}; do run_mode "$m"; done
echo "Bitti. Günlükler: $out/plymouthd-*.log"
