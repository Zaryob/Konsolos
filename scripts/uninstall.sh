#!/usr/bin/env bash
# Konsolos'u kaldırır ve Raspberry Pi OS'un kendi açılışına döner.
#   sudo scripts/uninstall.sh            # greetd'yi kapatır, LightDM'i açar, konsolos dosyalarını siler
#   sudo scripts/uninstall.sh --dry-run  # yalnızca yazar
#
# Eski pt35 ve yeni konsolos adlarının ikisi de silinir; karışık kurulumlarda da çalışır.
# cmdline.txt, config.txt ve greetd ayarı için en eski (ilk kurulumdan önceki) yedek
# geri yüklenir: önce /var/backups/pt35 (yeniden adlandırmadan önceki hâl), ilgili dosya
# orada yoksa /var/backups/konsolos.
set -euo pipefail
export LC_ALL=C

dry=0
[[ "${1:-}" == "--dry-run" ]] && dry=1
if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "Root gerekli: sudo $0" >&2
  exit 1
fi

say() { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }
run() { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }

boot="${KONSOLOS_BOOT:-/boot/firmware}"
[[ -d $boot ]] || boot=/boot

# Bir yedek kökünün en eski (ad sırasına göre ilk) alt dizini.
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

say "Servisler"
if command -v systemctl >/dev/null 2>&1; then
  run systemctl disable greetd.service || true
  if systemctl list-unit-files lightdm.service >/dev/null 2>&1; then
    run systemctl enable lightdm.service || true
  fi
fi

say "Yedekten geri yükleme"
src=""
for f in "$boot/cmdline.txt" "$boot/config.txt" /etc/greetd/config.toml; do
  for r in /var/backups/pt35 /var/backups/konsolos; do
    [[ -d $r ]] || continue
    src="$(oldest_backup "$r")" || continue
    [[ -e "$src$f" ]] || continue
    run cp -a "$src$f" "$f"
    break
  done
done

say "Konsolos ve pt35 dosyaları"
run rm -f /etc/systemd/system/greetd.service.d/konsolos.conf
run rm -f /etc/systemd/system/greetd.service.d/pt35.conf
run rm -f /etc/sysctl.d/90-konsolos-sysrq.conf
run rm -f /etc/sysctl.d/90-pt35-sysrq.conf
run rm -f /etc/pam.d/konsolos-lock
run rm -f /etc/pam.d/pt35-lock
run rm -f /usr/lib/tmpfiles.d/konsolos.conf
run rm -f /usr/lib/tmpfiles.d/pt35.conf
run rm -f /etc/polkit-1/rules.d/60-konsolos.rules

run rm -f /usr/bin/konsolos-greeter /usr/bin/konsolos-shell /usr/bin/konsolos-session \
          /usr/bin/konsolos-greeter-session /usr/bin/konsolos-term /usr/bin/konsolos-ssh \
          /usr/bin/konsolos-emulator /usr/bin/konsolos-retro
run rm -f /usr/bin/pt35-greeter /usr/bin/pt35-shell /usr/bin/pt35-session \
          /usr/bin/pt35-greeter-session /usr/bin/pt35-term /usr/bin/pt35-ssh \
          /usr/bin/pt35-emulator /usr/bin/pt35-retro

run rm -rf /usr/share/konsolos
run rm -rf /usr/share/pt35
run rm -rf /usr/share/plymouth/themes/konsolos
run rm -rf /usr/share/plymouth/themes/pt35

# Çekirdekler ve kullanıcı verisi kalır; yalnızca boş dizinler silinir.
for d in /usr/lib/konsolos/cores /usr/lib/konsolos /usr/lib/pt35/cores /usr/lib/pt35; do
  if [[ -d $d ]]; then run rmdir --ignore-fail-on-non-empty "$d"; fi
done

if command -v plymouth-set-default-theme >/dev/null 2>&1; then
  # Raspberry Pi OS'un kendi teması "pix"; yoksa varsayılana döner.
  if [[ -d /usr/share/plymouth/themes/pix ]]; then
    run plymouth-set-default-theme pix
  else
    run plymouth-set-default-theme --reset
  fi
  command -v update-initramfs >/dev/null 2>&1 && run update-initramfs -u
fi
run systemctl daemon-reload
if [[ -e /etc/apt/sources.list.d/tailscale.list ]]; then
  echo "Tailscale deposu duruyor: /etc/apt/sources.list.d/tailscale.list; tailscale paketi kaldırılmadı."
fi
echo "Paketler kaldırılmadı."
echo "Kaldırıldı. /etc/konsolos, /var/lib/konsolos-greeter, ~/Oyunlar, ~/.local/share/konsolos, varsa aynı yerlerdeki pt35 dizinleri, /var/backups altındaki yedekler ve kullanıcı çekirdekleri bırakıldı; istersen elle sil."
