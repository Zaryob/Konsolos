#!/usr/bin/env bash
# Konsolos kurulumu — Raspberry Pi OS (Trixie/Bookworm, Pi 5) için.
#
#   sudo scripts/install.sh --dry-run       # ne yapacağını yazar, hiçbir şeyi değiştirmez
#   sudo scripts/install.sh                 # paketleri kurar, derler, dosyaları yerleştirir
#   sudo scripts/install.sh --enable        # ayrıca LightDM'i kapatıp greetd'yi açar
#   sudo scripts/install.sh --only plymouth # yalnızca bir katman: plymouth | greeter | shell
#
# Değiştirdiği her sistem dosyasının yedeğini /var/backups/pt35/<zaman>/ altına alır.
# Geri almak için: sudo scripts/uninstall.sh
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
dry=0
enable_dm=0
deps=1
only="all"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dry-run) dry=1 ;;
    --enable) enable_dm=1 ;;
    --no-deps) deps=0 ;;
    --only) only="$2"; shift ;;
    -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
    *) echo "Bilinmeyen seçenek: $1" >&2; exit 2 ;;
  esac
  shift
done

if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "Root gerekli: sudo $0 $*" >&2
  exit 1
fi

boot="${PT35_BOOT:-/boot/firmware}"
[[ -d $boot ]] || boot=/boot
stamp="$(date +%Y%m%d-%H%M%S)"
backup="/var/backups/pt35/$stamp"

say()  { printf '\n\033[1;33m==> %s\033[0m\n' "$*"; }
run()  { echo "+ $*"; [[ $dry -eq 1 ]] || "$@"; }
want() { [[ $only == all || $only == "$1" ]]; }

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

# Bir satırı (cmdline.txt tek satırdır) parametre parametre, tekrar etmeden ekler.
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

# config.txt'ye eksik satırları ekler ([all] bölümünün sonuna)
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

if [[ -f /proc/device-tree/model ]]; then
  echo "Cihaz: $(tr -d '\0' < /proc/device-tree/model)"
fi
[[ $dry -eq 1 ]] && echo "(deneme kipi: hiçbir şey değişmeyecek)"

# ---------------------------------------------------------------------------
if [[ $deps -eq 1 ]]; then
  say "Paketler"
  pkgs=(cmake ninja-build g++ imagemagick fonts-jetbrains-mono fonts-inter
        qt6-base-dev qt6-declarative-dev qt6-wayland-dev qt6-wayland
        qt6-multimedia-dev libspeexdsp-dev libpam0g-dev libvterm-dev pkg-config qml6-module-qtquick-layouts
        qt6-tools-dev qt6-l10n-tools
        qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-shapes
        qml6-module-qtqml-workerscript qml6-module-qtwayland-compositor
        plymouth plymouth-label greetd
        qterminal mc btop whiptail curl unzip)
  run apt-get update
  run apt-get install -y "${pkgs[@]}"
fi

# ---------------------------------------------------------------------------
if want greeter || want shell; then
  say "Derleme"
  run cmake -S "$root" -B "$root/build/release" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  run cmake --build "$root/build/release"
  run cmake --install "$root/build/release"
  run install -Dm755 "$root/system/bin/pt35-term" /usr/bin/pt35-term
  run install -Dm755 "$root/system/bin/pt35-ssh" /usr/bin/pt35-ssh
  run install -Dm755 "$root/system/bin/pt35-emulator" /usr/bin/pt35-emulator

  say "Retro çekirdekleri"
  # QSG_RHI_BACKEND=opengl pt35-retro'nun kendi main() işlevinde ayarlanıyor; burada kurulacak bir şey yok.
  retro_user="${SUDO_USER:-${USER:-root}}"
  retro_home="$(getent passwd "$retro_user" 2>/dev/null | cut -d: -f6 || true)"
  [[ -n ${retro_home:-} ]] || retro_home="${HOME:-/root}"

  core_dirs=(/usr/lib/pt35/cores)
  deb_dirs=()
  for d in /usr/lib/*/libretro; do
    if [[ -d $d ]]; then
      deb_dirs+=("$d")
      core_dirs+=("$d")
    fi
  done
  core_dirs+=("$retro_home/.local/share/pt35/retro/cores")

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
        echo "  $f (.info yok)"
      fi
    done
  done

  for d in "${deb_dirs[@]}"; do
    for f in "$d"/*_libretro.so; do
      if [[ ! -e $f ]]; then continue; fi
      if [[ ! -e "/usr/lib/pt35/cores/$(basename "$f")" ]]; then
        echo "  pt35-retro bu çekirdeği görmüyor: $f"
        echo "    sudo ln -s \"$f\" /usr/lib/pt35/cores/"
      fi
    done
  done

  if [[ $retro_found -eq 0 ]]; then
    echo "Çekirdek bulunamadı; aranan dizinler: ${core_dirs[*]}."
    echo "Kullanıcı olarak 'pt35-emulator' komutunu çalıştırıp çekirdekleri kurabilirsiniz (whiptail menüsü ya da 'pt35-emulator kur temel')."
  fi

  if [[ ! -d "$retro_home/Oyunlar" ]]; then
    run install -d -o "$retro_user" -g "$(id -gn "$retro_user")" \
      "$retro_home/Oyunlar" "$retro_home/Oyunlar/"{nes,snes,gb,gbc,gba,md,psx}
  else
    echo "  $retro_home/Oyunlar zaten var, dokunulmadı"
  fi

  say "EGLFS ekran ayarı"
  run mkdir -p /etc/pt35
  if [[ -f /etc/pt35/eglfs-kms.json ]]; then
    echo "/etc/pt35/eglfs-kms.json var, dokunulmadı"
  else
    drm_lines=""
    if [[ -d /sys/class/drm ]]; then
      drm_lines="$("$root/scripts/pt35-find-drm.sh" 2>/dev/null || true)"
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
      echo "EGLFS çıkışı: $qt_name ($chosen_conn), 640x480"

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
        echo "+ /etc/pt35/eglfs-kms.json:"
        printf '%s\n' "$json"
      else
        printf '%s\n' "$json" > /etc/pt35/eglfs-kms.json
        echo "+ /etc/pt35/eglfs-kms.json yazıldı"
      fi
    else
      echo "UYARI: Bağlı ekran konektörü bulunamadı; şablon /etc/pt35/eglfs-kms.json kuruluyor. Şablon DPI1 varsayıyor ve bu cihazda diğer çıkışları kapatabilir (siyah ekran). Bağlı konektörü elle kontrol edin: $root/scripts/pt35-find-drm.sh" >&2
      run install -Dm644 "$root/system/eglfs/eglfs-kms.json" /etc/pt35/eglfs-kms.json
    fi
  fi
fi

# ---------------------------------------------------------------------------
if want plymouth; then
  say "Plymouth teması"
  run rm -rf /usr/share/plymouth/themes/pt35
  run cp -r "$root/plymouth/pt35" /usr/share/plymouth/themes/pt35
  if command -v plymouth-set-default-theme >/dev/null 2>&1; then
    run plymouth-set-default-theme pt35
  else
    backup_file /etc/plymouth/plymouthd.conf
    echo "+ /etc/plymouth/plymouthd.conf -> Theme=pt35"
    [[ $dry -eq 1 ]] || { mkdir -p /etc/plymouth; printf '[Daemon]\nTheme=pt35\n' > /etc/plymouth/plymouthd.conf; }
  fi

  say "Açılış ayarları ($boot)"
  backup_file "$boot/cmdline.txt"
  backup_file "$boot/config.txt"
  if [[ -f $boot/cmdline.txt ]]; then
    # shellcheck disable=SC2046
    add_cmdline_params "$boot/cmdline.txt" $(cat "$root/system/boot/cmdline.ek")
  else
    echo "UYARI: $boot/cmdline.txt yok, çekirdek parametreleri eklenmedi"
  fi
  if [[ -d $boot/overlays && ! -f $boot/overlays/waveshare-35dpi-5b.dtbo ]]; then
    echo "UYARI: $boot/overlays/waveshare-35dpi-5b.dtbo yok. Waveshare'in 3.5HDMI_E_DTBO paketinden kopyalanmadan ekran açılmaz."
  fi
  if [[ -f $boot/config.txt ]]; then
    add_config_lines "$boot/config.txt" "$root/system/boot/config.txt.ek"
  fi
  if command -v update-initramfs >/dev/null 2>&1; then
    run update-initramfs -u
  fi
fi

# ---------------------------------------------------------------------------
if want greeter; then
  say "greetd ve giriş ekranı"
  backup_file /etc/greetd/config.toml
  run install -Dm644 "$root/system/greetd/config.toml" /etc/greetd/config.toml
  run install -Dm755 "$root/system/bin/pt35-greeter-session" /usr/bin/pt35-greeter-session
  run install -Dm644 "$root/system/systemd/greetd.service.d/pt35.conf" /etc/systemd/system/greetd.service.d/pt35.conf
  run install -Dm644 "$root/system/tmpfiles/pt35.conf" /usr/lib/tmpfiles.d/pt35.conf
  run systemd-tmpfiles --create /usr/lib/tmpfiles.d/pt35.conf
  run install -Dm644 "$root/system/sysctl/90-pt35-sysrq.conf" /etc/sysctl.d/90-pt35-sysrq.conf
  run sysctl -p /etc/sysctl.d/90-pt35-sysrq.conf
  # logind ekran ve girdi erişimini zaten veriyor; gruplar yedek yol.
  if getent passwd _greetd >/dev/null; then
    run usermod -aG video,render,input _greetd
  fi
  run systemctl daemon-reload
fi

if want shell; then
  say "Oturum"
  run install -Dm755 "$root/system/bin/pt35-session" /usr/bin/pt35-session
  run install -Dm644 "$root/system/pam.d/pt35-lock" /etc/pam.d/pt35-lock
fi

# ---------------------------------------------------------------------------
if [[ $enable_dm -eq 1 ]]; then
  say "Ekran yöneticisi: LightDM -> greetd"
  backup_file /etc/systemd/system/display-manager.service
  if systemctl list-unit-files lightdm.service >/dev/null 2>&1; then
    run systemctl disable lightdm.service || true
  fi
  run systemctl enable greetd.service
  echo "Yeniden başlatınca pt35 giriş ekranı gelecek. Geri almak için: sudo scripts/uninstall.sh"
else
  echo
  echo "Ekran yöneticisi değiştirilmedi. Denemek için:"
  echo "  sudo systemctl stop lightdm && sudo systemctl start greetd"
  echo "Kalıcı yapmak için: sudo $0 --enable --no-deps --only greeter"
fi

[[ -d $backup ]] && echo "Yedekler: $backup"
say "Bitti"
