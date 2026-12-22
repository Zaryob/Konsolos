#!/usr/bin/env bash
# Konsolos'u kaldırır ve Raspberry Pi OS'un kendi açılışına döner.
#   sudo scripts/uninstall.sh            # greetd'yi kapatır, LightDM'i açar, konsolos dosyalarını siler
#   sudo scripts/uninstall.sh --dry-run  # yalnızca yazar
#
# Eski pt35 ve yeni konsolos adlarının ikisi de silinir; karışık kurulumlarda da çalışır.
# cmdline.txt ve config.txt en eski yedekten geri yüklenmez (kart başka karta klonlanmış
# ya da config.txt sonradan değişmiş olabilir; root=PARTUUID eski karta ait olabilir).
# Bunun yerine yalnızca scripts/install.sh'ın eklediği parametreler/satırlar mevcut
# dosyalardan çıkarılır; en eski yedekte de bulunanlar (yani bizim eklemediğimiz)
# korunur. greetd ayarı ise en eski yedekten geri yüklenir: önce /var/backups/pt35,
# ilgili dosya orada yoksa /var/backups/konsolos.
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

# scripts/install.sh cmdline.txt'ye system/boot/cmdline.ek içindeki parametreleri
# (add_cmdline_params), config.txt'ye system/boot/config.txt.ek içindeki satırları
# (add_config_lines) ekler. Aynı listeler burada da tutulur; depo duruyorsa asıl
# kaynaktan tazelenir, yoksa aşağıdaki yedek liste kullanılır.
root="$(cd "$(dirname "$0")/.." && pwd)"
install_cmdline_params=(quiet splash plymouth.ignore-serial-consoles logo.nologo vt.global_cursor_default=0)
install_config_lines=(disable_splash=1)
if [[ -f $root/system/boot/cmdline.ek ]]; then
  mapfile -t install_cmdline_params < <(tr -s '[:space:]' '\n' < "$root/system/boot/cmdline.ek" | grep -v '^$' || true)
fi
if [[ -f $root/system/boot/config.txt.ek ]]; then
  # Donanım satırları (dtoverlay, dtparam) çıkarılmaz: ekran onlarsız hiç açılmaz.
  mapfile -t install_config_lines < <(grep -vE '^(#|$|dtoverlay=|dtparam=)' "$root/system/boot/config.txt.ek" || true)
fi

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

# Verilen dosyanın en eski yedek kopyasının yolunu yazar (pt35 önce, sonra konsolos).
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

# cmdline.txt'den yalnızca install.sh'ın eklediği parametreleri çıkarır. En eski
# yedekte bulunan parametre bizim değildir, korunur. Sonuç tek satır kalır; boşsa
# ya da root= içermiyorsa dosyaya hiç dokunulmaz.
remove_cmdline_added() {
  local file="$1" oldest="${2:-}"
  local line oldest_line="" tok p out=() skip new tmp
  [[ -f $file ]] || return 0
  line="$(head -1 "$file")"
  if [[ -z $line ]]; then echo "UYARI: $file boş, dokunulmadı" >&2; return 0; fi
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
    echo "UYARI: $file yeni hâli geçersiz (boş ya da root= yok); dosya değiştirilmedi" >&2
    return 0
  fi
  if [[ "$new" == "$line" ]]; then
    echo "  $file: çıkarılacak parametre yok"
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

# config.txt'den yalnızca install.sh'ın eklediği satırları çıkarır. En eski yedekte
# bulunan satır bizim değildir, korunur.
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
    echo "  $file: çıkarılacak satır yok"
    if [[ $dry -eq 0 && -n $tmp ]]; then rm -f "$tmp"; fi
    return 0
  fi
  if [[ $dry -eq 1 ]]; then return 0; fi
  chmod --reference="$file" "$tmp" 2>/dev/null || true
  mv "$tmp" "$file"
}

say "Servisler"
if command -v systemctl >/dev/null 2>&1; then
  lightdm_var=0
  if [[ -f /lib/systemd/system/lightdm.service || -f /usr/lib/systemd/system/lightdm.service ]]; then
    lightdm_var=1
  elif systemctl list-unit-files lightdm.service 2>/dev/null | grep '^lightdm\.service' >/dev/null; then
    lightdm_var=1
  fi
  if [[ $lightdm_var -eq 1 ]]; then
    # Önce LightDM'i aç; başarısız olursa greetd'yi kapatma ki cihazda giriş kalsın.
    if run systemctl enable lightdm.service; then
      run systemctl disable greetd.service || true
    else
      echo "UYARI: lightdm.service etkinleştirilemedi; greetd açık bırakıldı (giriş kalsın)." >&2
    fi
  else
    echo "UYARI: lightdm.service yok; greetd kapatılmadı (cihazda giriş kalsın)." >&2
  fi
fi

say "Yedekten geri yükleme"

# Önce mevcut dosyaları sakla; sonra yalnızca gerekeni değiştir.
now="$(date +%Y%m%d-%H%M%S)"
save="/var/backups/konsolos/kaldirma-$now"
for f in "$boot/cmdline.txt" "$boot/config.txt" /etc/greetd/config.toml; do
  [[ -e $f ]] || continue
  run mkdir -p "$save$(dirname "$f")"
  run cp -a "$f" "$save$f"
done
echo "  kaldırma öncesi kopyalar: $save"

# cmdline.txt: yalnızca install.sh'ın eklediği parametreleri çıkar.
old_cmdline="$(oldest_file "$boot/cmdline.txt" || true)"
remove_cmdline_added "$boot/cmdline.txt" "$old_cmdline"

# config.txt: yalnızca install.sh'ın eklediği satırları çıkar.
old_config="$(oldest_file "$boot/config.txt" || true)"
remove_config_added "$boot/config.txt" "$old_config"

# greetd ayarı en eski yedekten geri yüklenir.
old_greetd="$(oldest_file /etc/greetd/config.toml || true)"
if [[ -n $old_greetd ]]; then
  run cp -a "$old_greetd" /etc/greetd/config.toml
fi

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
# Günlük ayarı kaldırılır; yazılmış günlükler /var/log/journal içinde kalır.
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
