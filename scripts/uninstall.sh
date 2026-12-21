#!/usr/bin/env bash
# Konsolos'u kaldırır ve Raspberry Pi OS'un kendi açılışına döner.
#   sudo scripts/uninstall.sh            # greetd'yi kapatır, LightDM'i açar, pt35 dosyalarını siler
#   sudo scripts/uninstall.sh --dry-run  # yalnızca yazar
# cmdline.txt, config.txt ve greetd ayarı için en eski (ilk kurulumdan önceki) yedek geri yüklenir.
set -euo pipefail

dry=0
[[ "${1:-}" == "--dry-run" ]] && dry=1
if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "Root gerekli: sudo $0" >&2
  exit 1
fi
run() { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }

boot="${PT35_BOOT:-/boot/firmware}"
[[ -d $boot ]] || boot=/boot

run systemctl disable greetd.service || true
if systemctl list-unit-files lightdm.service >/dev/null 2>&1; then
  run systemctl enable lightdm.service || true
fi

# En eski yedek, pt35 kurulmadan önceki hâldir.
latest="$(ls -1d /var/backups/pt35/* 2>/dev/null | head -1 || true)"
if [[ -n $latest ]]; then
  for f in "$boot/cmdline.txt" "$boot/config.txt" /etc/greetd/config.toml; do
    [[ -e "$latest$f" ]] && run cp -a "$latest$f" "$f"
  done
fi

run rm -f /etc/systemd/system/greetd.service.d/pt35.conf
run rm -f /etc/sysctl.d/90-pt35-sysrq.conf
run rm -f /etc/pam.d/pt35-lock
run rm -f /usr/bin/pt35-greeter /usr/bin/pt35-shell /usr/bin/pt35-session /usr/bin/pt35-greeter-session \
          /usr/bin/pt35-term /usr/bin/pt35-ssh /usr/bin/pt35-emulator /usr/bin/pt35-retro \
          /usr/lib/tmpfiles.d/pt35.conf
run rm -rf /usr/share/pt35 /usr/share/plymouth/themes/pt35

# Çekirdekler ve kullanıcı verisi kalır; yalnızca boş dizinler silinir.
run rmdir --ignore-fail-on-non-empty /usr/lib/pt35/cores /usr/lib/pt35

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
echo "Kaldırıldı. /etc/pt35, /var/lib/pt35-greeter, ~/Oyunlar, ~/.local/share/pt35 ve kullanıcı çekirdekleri bırakıldı; istersen elle sil."
