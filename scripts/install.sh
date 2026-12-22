#!/usr/bin/env bash
# Konsolos kurulumu — Raspberry Pi OS (Trixie/Bookworm, Pi 5) için.
#
#   sudo scripts/install.sh --dry-run         # ne yapacağını yazar, hiçbir şeyi değiştirmez
#   sudo scripts/install.sh                   # paketleri kurar, derler, dosyaları yerleştirir
#   sudo scripts/install.sh --enable          # ayrıca LightDM'i kapatıp greetd'yi açar
#   sudo scripts/install.sh --only plymouth   # yalnızca bir katman: plymouth | greeter | shell
#   sudo scripts/install.sh --tailscale       # Tailscale deposunu ekler ve tailscale paketini kurar (isteğe bağlı)
#   sudo scripts/install.sh --eski-temizle    # eski pt35 dosyalarını siler; yeniden başlatıp giriş yaptıktan sonra
#
# Yeniden adlandırmadan sonraki ilk kurulum tam olmalı (--only kullanılmaz): greetd
# yeniden başlayana kadar çalışan oturum pt35-greeter-session/pt35-session/pt35-shell
# kullanılır ve pt35-shell de /etc/pam.d/pt35-lock ile /usr/bin/pt35-retro'ya ihtiyaç
# duyar. Bu yüzden ilk kurulumda eski dosyalar silinmez; yeni adlar yanına kurulur,
# ayarlar yeni adlara kopyalanır, temizlik --eski-temizle ile ayrıca yapılır.
#
# Değiştirdiği her sistem dosyasının yedeğini /var/backups/konsolos/<zaman>/ altına alır.
# Geri almak için: sudo scripts/uninstall.sh
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
dry=0
enable_dm=0
deps=1
only="all"
clean_old=0
tailscale=0

usage() {
  cat <<'EOF'
Kullanım: scripts/install.sh [seçenekler]

  --dry-run        Ne yapılacağını yazar, hiçbir şeyi değiştirmez
  --enable         LightDM'i kapatıp greetd'yi açar
  --no-deps        Paket kurulumunu atlar
  --only KATMAN    Yalnızca bir katman: plymouth | greeter | shell
  --tailscale      Tailscale'in kendi deposunu ekler ve tailscale paketini kurar
                   (üçüncü taraf depoya güvenildiği için isteğe bağlı)
  --eski-temizle   Eski pt35 dosyalarını siler (yeniden başlatıp giriş yaptıktan sonra)
  -h, --help       Bu metni gösterir
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dry-run) dry=1 ;;
    --enable) enable_dm=1 ;;
    --no-deps) deps=0 ;;
    --only)
      if [[ $# -lt 2 ]]; then
        echo "--only bir katman adı ister" >&2
        exit 2
      fi
      only="$2"
      shift
      ;;
    --tailscale) tailscale=1 ;;
    --eski-temizle) clean_old=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Bilinmeyen seçenek: $1" >&2; exit 2 ;;
  esac
  shift
done

if [[ $dry -eq 0 && $EUID -ne 0 ]]; then
  echo "Root gerekli: sudo $0" >&2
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

# Eski pt35 kurulumunun izleri (herhangi biri varsa eski kurulum var demektir).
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

# Eski pt35 ayarlarını yeni adlara kopyalar; hiçbir eski dosyayı silmez.
migrate_copy_old() {
  local f base user home group

  if [[ -d /etc/pt35 ]]; then
    run mkdir -p /etc/konsolos
    for f in /etc/pt35/*; do
      [[ -e $f ]] || continue
      base="$(basename "$f")"
      if [[ -e /etc/konsolos/$base ]]; then
        echo "  /etc/konsolos/$base zaten var, kopyalanmadı"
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
        echo "  /usr/lib/konsolos/cores/$base zaten var, kopyalanmadı"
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

# Eski ve yeni greetd drop-in'lerini karşılaştırır; çakışan anahtarları bildirir.
check_greetd_dropins() {
  local old=/etc/systemd/system/greetd.service.d/pt35.conf
  local new="$root/system/systemd/greetd.service.d/konsolos.conf"
  local line key value
  [[ -f $old ]] || return 0
  echo "  Eski drop-in duruyor: $old"
  while IFS= read -r line; do
    [[ $line =~ ^[[:space:]]*([A-Za-z]+)[[:space:]]*=(.*)$ ]] || continue
    key="${BASH_REMATCH[1]}"
    value="${BASH_REMATCH[2]}"
    if grep -qE "^[[:space:]]*${key}[[:space:]]*=" "$new"; then
      echo "  $key: iki drop-in'de de var ($value); aynı anahtar, systemd son değeri kullanır"
    else
      echo "  $key=$value yalnızca eski drop-in'de; greetd yeniden başlayana kadar etkili"
    fi
  done < "$old"
}

# --eski-temizle: yalnızca eski pt35 dosyalarını siler, yeni bir şey kurmaz.
clean_old_files() {
  local problems=()
  local d comm ts epoch mtime theme base f user home p

  if [[ ! -x /usr/bin/konsolos-greeter-session ]]; then
    problems+=("/usr/bin/konsolos-greeter-session yok ya da çalıştırılabilir değil")
  fi
  if [[ ! -e /usr/bin/konsolos-session ]]; then
    problems+=("/usr/bin/konsolos-session yok")
  fi
  if [[ ! -e /usr/bin/konsolos-shell ]]; then
    problems+=("/usr/bin/konsolos-shell yok")
  fi
  if [[ ! -e /etc/pam.d/konsolos-lock ]]; then
    problems+=("/etc/pam.d/konsolos-lock yok")
  fi

  if [[ ! -f /etc/greetd/config.toml ]]; then
    problems+=("/etc/greetd/config.toml yok")
  else
    if ! grep -q 'konsolos-greeter-session' /etc/greetd/config.toml; then
      problems+=("/etc/greetd/config.toml konsolos-greeter-session içermiyor")
    fi
    if grep -q 'pt35' /etc/greetd/config.toml; then
      problems+=("/etc/greetd/config.toml hâlâ pt35 içeriyor")
    fi
  fi

  # comm 15 karaktere kırpılır ("pt35-greeter-se"); hepsi "pt35-" ile başlar.
  for d in /proc/[0-9]*; do
    [[ -r $d/comm ]] || continue
    comm=""
    read -r comm < "$d/comm" 2>/dev/null || continue
    if [[ $comm == pt35-* ]]; then
      problems+=("eski süreç çalışıyor: ${comm} (pid ${d#/proc/})")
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
        problems+=("greetd, /etc/greetd/config.toml değiştikten sonra yeniden başlatılmadı; cihazı yeniden başlatın: sudo reboot")
      fi
    fi
  fi

  if (( ${#problems[@]} > 0 )); then
    if [[ $dry -eq 1 ]]; then
      echo "UYARI: eski dosyalar şu an silinemez:" >&2
      for p in "${problems[@]}"; do echo "  - $p" >&2; done
      echo "UYARI: deneme kipinde yalnızca liste gösteriliyor." >&2
    else
      echo "Eski pt35 dosyaları silinmedi:" >&2
      for p in "${problems[@]}"; do echo "  - $p" >&2; done
      exit 1
    fi
  fi

  say "Eski pt35 komutları"
  run rm -f /usr/bin/pt35-shell /usr/bin/pt35-retro /usr/bin/pt35-greeter \
            /usr/bin/pt35-greeter-session /usr/bin/pt35-session /usr/bin/pt35-term \
            /usr/bin/pt35-ssh /usr/bin/pt35-emulator

  say "Eski pt35 yapılandırması"
  run rm -f /etc/pam.d/pt35-lock
  run rm -f /etc/sysctl.d/90-pt35-sysrq.conf
  run rm -f /etc/systemd/system/greetd.service.d/pt35.conf
  run rm -f /usr/lib/tmpfiles.d/pt35.conf

  # /etc/pt35: yalnızca /etc/konsolos ile birebir aynı dosyalar silinir.
  if [[ -d /etc/pt35 ]]; then
    say "/etc/pt35 (yalnızca /etc/konsolos ile aynı olanlar)"
    for f in /etc/pt35/*; do
      [[ -f $f ]] || continue
      base="$(basename "$f")"
      if [[ -f /etc/konsolos/$base ]] && cmp -s "$f" "/etc/konsolos/$base"; then
        run rm -f "$f"
      else
        echo "  korundu: $f (konsolos karşılığı yok ya da farklı)"
      fi
    done
    run rmdir --ignore-fail-on-non-empty /etc/pt35
  fi

  # /usr/lib/pt35/cores: aynı kural.
  if [[ -d /usr/lib/pt35/cores ]]; then
    say "/usr/lib/pt35/cores (yalnızca /usr/lib/konsolos/cores ile aynı olanlar)"
    for f in /usr/lib/pt35/cores/*; do
      [[ -f $f ]] || continue
      base="$(basename "$f")"
      if [[ -f /usr/lib/konsolos/cores/$base ]] && cmp -s "$f" "/usr/lib/konsolos/cores/$base"; then
        run rm -f "$f"
      else
        echo "  korundu: $f"
      fi
    done
    run rmdir --ignore-fail-on-non-empty /usr/lib/pt35/cores
    run rmdir --ignore-fail-on-non-empty /usr/lib/pt35
  fi

  say "Eski veri dizinleri"
  run rm -rf /usr/share/pt35
  run rm -rf /var/lib/pt35-greeter

  theme=""
  if [[ -f /etc/plymouth/plymouthd.conf ]]; then
    theme="$(awk -F= '/^[[:space:]]*Theme[[:space:]]*=/{gsub(/[[:space:]]/,"",$2); print $2; exit}' /etc/plymouth/plymouthd.conf)"
  fi
  if [[ $theme == pt35 ]]; then
    echo "  Plymouth teması hâlâ pt35; /usr/share/plymouth/themes/pt35 silinmedi"
  else
    run rm -rf /usr/share/plymouth/themes/pt35
  fi

  if command -v systemctl >/dev/null 2>&1; then
    run systemctl daemon-reload
  fi

  echo
  echo "Silinmeyenler (elle silinebilir):"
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

  say "Bitti"
}

# ---------------------------------------------------------------------------
if [[ $clean_old -eq 1 ]]; then
  clean_old_files
  exit 0
fi

# Eski kurulumda --only ile başlanırsa kullanıcı kilitli kalabilir.
if [[ $only != all ]] && old_names_present && ! new_names_installed; then
  msg="Eski pt35 kurulumu bulundu ama yeni dosyalar henüz kurulmadı. Yeniden adlandırmadan sonraki ilk kurulum tam olmalı: sudo scripts/install.sh --no-deps"
  if [[ $dry -eq 1 ]]; then
    echo "UYARI: $msg" >&2
  else
    echo "$msg" >&2
    exit 1
  fi
fi

if [[ -f /proc/device-tree/model ]]; then
  echo "Cihaz: $(tr -d '\0' < /proc/device-tree/model)"
fi
[[ $dry -eq 1 ]] && echo "(deneme kipi: hiçbir şey değişmeyecek)"

# ---------------------------------------------------------------------------
if [[ $deps -eq 1 ]]; then
  say "Paketler"
  run apt-get update
  run env DEBIAN_FRONTEND=noninteractive apt-get install -y \
    "${build_pkgs[@]}" "${runtime_pkgs[@]}"

  # RAR arşivleri (çok parçalı oyun arşivleri) için 7-Zip'in RAR desteği.
  # Debian'ın non-free bölümünde; bölüm kapalıysa kurulum durmaz, uyarılır.
  if [[ -n "$(apt-cache policy 7zip-rar 2>/dev/null | awk '/Candidate:/ && $2 != "(none)" {print $2}')" ]]; then
    run env DEBIAN_FRONTEND=noninteractive apt-get install -y 7zip-rar
  else
    echo "UYARI: 7zip-rar bulunamadı; apt kaynaklarında non-free bölümü açık değil." >&2
  fi

  if [[ $tailscale -eq 1 ]]; then
    say "Tailscale deposu"
    codename=""
    if [[ -r /etc/os-release ]]; then
      codename="$(awk -F= '$1 == "VERSION_CODENAME" { gsub(/"/, "", $2); print $2; exit }' /etc/os-release)"
    fi
    if [[ -z $codename ]]; then
      echo "UYARI: /etc/os-release içinde VERSION_CODENAME yok; Tailscale kurulmadı" >&2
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
      echo "Tailscale kuruldu. Giriş için: sudo tailscale up"
    fi
  fi
fi

# ---------------------------------------------------------------------------
# Tam kurulumda eski ayarlar yeni adlara taşınır; eski dosyalara dokunulmaz.
if [[ $only == all ]] && old_names_present; then
  say "pt35 -> konsolos geçişi (eski dosyalar silinmez)"
  migrate_copy_old
fi

# ---------------------------------------------------------------------------
if want greeter || want shell; then
  say "Derleme"
  run cmake -S "$root" -B "$root/build/release" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  run cmake --build "$root/build/release"
  run cmake --install "$root/build/release"
  run install -Dm755 "$root/system/bin/konsolos-term" /usr/bin/konsolos-term
  run install -Dm755 "$root/system/bin/konsolos-ssh" /usr/bin/konsolos-ssh
  run install -Dm755 "$root/system/bin/konsolos-emulator" /usr/bin/konsolos-emulator
  run install -Dm755 "$root/system/bin/konsolos-assistant" /usr/bin/konsolos-assistant
  run install -Dm755 "$root/system/bin/kons" /usr/bin/kons
  run install -Dm644 "$root/system/systemd/user/konsolos-assistant.service" \
    /usr/lib/systemd/user/konsolos-assistant.service
  run install -Dm644 "$root/system/systemd/user/mpd.socket.d/konsolos.conf" \
    /usr/lib/systemd/user/mpd.socket.d/konsolos.conf

  say "Retro çekirdekleri"
  # QSG_RHI_BACKEND=opengl konsolos-retro'nun kendi main() işlevinde ayarlanıyor; burada kurulacak bir şey yok.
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
        echo "  $f (.info yok)"
      fi
    done
  done

  for d in "${deb_dirs[@]}"; do
    for f in "$d"/*_libretro.so; do
      if [[ ! -e $f ]]; then continue; fi
      if [[ ! -e "/usr/lib/konsolos/cores/$(basename "$f")" ]]; then
        echo "  konsolos-retro bu çekirdeği görmüyor: $f"
        echo "    sudo ln -s \"$f\" /usr/lib/konsolos/cores/"
      fi
    done
  done

  if [[ $retro_found -eq 0 ]]; then
    echo "Çekirdek bulunamadı; aranan dizinler: ${core_dirs[*]}."
    echo "Kullanıcı olarak 'konsolos-emulator' komutunu çalıştırıp çekirdekleri kurabilirsiniz (whiptail menüsü ya da 'konsolos-emulator kur temel')."
  fi

  if [[ ! -d "$retro_home/Oyunlar" ]]; then
    run install -d -o "$retro_user" -g "$(id -gn "$retro_user")" \
      "$retro_home/Oyunlar" "$retro_home/Oyunlar/"{nes,snes,gb,gbc,gba,md,psx}
  else
    echo "  $retro_home/Oyunlar zaten var, dokunulmadı"
  fi

  say "EGLFS ekran ayarı"
  run mkdir -p /etc/konsolos
  if [[ -f /etc/konsolos/eglfs-kms.json ]]; then
    echo "/etc/konsolos/eglfs-kms.json var, dokunulmadı"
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
        echo "+ /etc/konsolos/eglfs-kms.json:"
        printf '%s\n' "$json"
      else
        printf '%s\n' "$json" > /etc/konsolos/eglfs-kms.json
        echo "+ /etc/konsolos/eglfs-kms.json yazıldı"
      fi
    else
      echo "UYARI: Bağlı ekran konektörü bulunamadı; şablon /etc/konsolos/eglfs-kms.json kuruluyor. Şablon DPI1 varsayıyor ve bu cihazda diğer çıkışları kapatabilir (siyah ekran). Bağlı konektörü elle kontrol edin: $root/scripts/konsolos-find-drm.sh" >&2
      run install -Dm644 "$root/system/eglfs/eglfs-kms.json" /etc/konsolos/eglfs-kms.json
    fi
  fi
fi

# ---------------------------------------------------------------------------
if want plymouth; then
  say "Plymouth teması"
  run rm -rf /usr/share/plymouth/themes/konsolos
  run cp -R "$root/plymouth/konsolos" /usr/share/plymouth/themes/konsolos
  if command -v plymouth-set-default-theme >/dev/null 2>&1; then
    run plymouth-set-default-theme konsolos
  else
    backup_file /etc/plymouth/plymouthd.conf
    echo "+ /etc/plymouth/plymouthd.conf -> Theme=konsolos"
    [[ $dry -eq 1 ]] || { mkdir -p /etc/plymouth; printf '[Daemon]\nTheme=konsolos\n' > /etc/plymouth/plymouthd.conf; }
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
  run install -Dm755 "$root/system/bin/konsolos-greeter-session" /usr/bin/konsolos-greeter-session
  run install -Dm644 "$root/system/systemd/greetd.service.d/konsolos.conf" /etc/systemd/system/greetd.service.d/konsolos.conf
  check_greetd_dropins
  run install -Dm644 "$root/system/tmpfiles/konsolos.conf" /usr/lib/tmpfiles.d/konsolos.conf
  run systemd-tmpfiles --create /usr/lib/tmpfiles.d/konsolos.conf
  run install -Dm644 "$root/system/sysctl/90-konsolos-sysrq.conf" /etc/sysctl.d/90-konsolos-sysrq.conf
  run sysctl -p /etc/sysctl.d/90-konsolos-sysrq.conf
  # logind ekran ve girdi erişimini zaten veriyor; gruplar yedek yol.
  if getent passwd _greetd >/dev/null; then
    run usermod -aG video,render,input _greetd
  fi
  run systemctl daemon-reload
fi

if want shell; then
  say "Oturum"
  run install -Dm755 "$root/system/bin/konsolos-session" /usr/bin/konsolos-session
  run install -Dm644 "$root/system/pam.d/konsolos-lock" /etc/pam.d/konsolos-lock
  if [[ -d /etc/polkit-1/rules.d ]]; then
    run install -m644 -o root -g root "$root/system/polkit/60-konsolos.rules" \
      /etc/polkit-1/rules.d/60-konsolos.rules
  else
    echo "UYARI: /etc/polkit-1/rules.d yok; polkit kuralı kurulmadı" >&2
  fi

  # Kalıcı sistem günlüğü: beklenmedik bir kapanmadan sonra nedeni görülebilsin.
  run install -Dm644 "$root/system/journald/60-konsolos.conf" /etc/systemd/journald.conf.d/60-konsolos.conf
  run install -d -m 2755 -g systemd-journal /var/log/journal
  run systemctl restart systemd-journald
  run journalctl --flush
fi

# ---------------------------------------------------------------------------
if [[ $enable_dm -eq 1 ]]; then
  say "Ekran yöneticisi: LightDM -> greetd"

  # greetd'ye geçmeden önce giriş için gereken her şeyin yerinde olduğunu doğrula.
  # Eksik varsa LightDM'e dokunmuyoruz; aksi hâlde cihazda giriş kalmayabilir.
  dm_eksik=()
  greetd_units=0
  if command -v systemctl >/dev/null 2>&1; then
    greetd_units="$(systemctl list-unit-files greetd.service 2>/dev/null || true)"
    if [[ $greetd_units == *greetd.service* ]]; then greetd_units=1; else greetd_units=0; fi
  fi
  if [[ $greetd_units -eq 0 && ( -f /lib/systemd/system/greetd.service || -f /usr/lib/systemd/system/greetd.service ) ]]; then
    greetd_units=1
  fi
  if [[ $greetd_units -eq 0 ]]; then dm_eksik+=("greetd.service (systemctl list-unit-files / birim dosyası)"); fi
  if [[ ! -x /usr/bin/konsolos-greeter ]]; then dm_eksik+=("/usr/bin/konsolos-greeter"); fi
  if [[ ! -x /usr/bin/konsolos-greeter-session ]]; then dm_eksik+=("konsolos-greeter-session (/usr/bin/konsolos-greeter-session)"); fi
  if [[ ! -x /usr/bin/konsolos-session ]]; then dm_eksik+=("konsolos-session (/usr/bin/konsolos-session)"); fi
  if [[ ! -x /usr/bin/konsolos-shell ]]; then dm_eksik+=("konsolos-shell (/usr/bin/konsolos-shell)"); fi
  if [[ ! -f /etc/pam.d/konsolos-lock ]]; then dm_eksik+=("/etc/pam.d/konsolos-lock"); fi
  if [[ ! -f /etc/greetd/config.toml ]] || ! grep -q 'konsolos-greeter-session' /etc/greetd/config.toml; then
    dm_eksik+=("/etc/greetd/config.toml (konsolos-greeter-session içermeli)")
  fi

  if [[ $dry -eq 1 ]]; then
    echo "(deneme kipi) Denetlenecekler:"
    echo "  greetd.service (systemctl list-unit-files / birim dosyası)"
    echo "  /usr/bin/konsolos-greeter"
    echo "  konsolos-greeter-session (/usr/bin/konsolos-greeter-session)"
    echo "  konsolos-session (/usr/bin/konsolos-session)"
    echo "  konsolos-shell (/usr/bin/konsolos-shell)"
    echo "  /etc/pam.d/konsolos-lock"
    echo "  /etc/greetd/config.toml (konsolos-greeter-session)"
    if (( ${#dm_eksik[@]} > 0 )); then
      echo "(deneme kipi) Eksik görünenler; gerçek çalıştırmada burada durulur:"
      for e in "${dm_eksik[@]}"; do echo "  - $e"; done
    fi
  elif (( ${#dm_eksik[@]} > 0 )); then
    echo "Şunlar eksik:" >&2
    for e in "${dm_eksik[@]}"; do echo "  - $e" >&2; done
    echo "Ekran yöneticisi değiştirilmedi." >&2
    exit 1
  fi

  backup_file /etc/systemd/system/display-manager.service
  # Önce greetd'yi aç; başarısız olursa LightDM'e dokunmadan çık.
  if ! run systemctl enable greetd.service; then
    echo "greetd.service etkinleştirilemedi; LightDM açık kalıyor, ekran yöneticisi değiştirilmedi." >&2
    exit 1
  fi
  if systemctl list-unit-files lightdm.service >/dev/null 2>&1; then
    run systemctl disable lightdm.service || true
  fi
  echo "Yeniden başlatınca konsolos giriş ekranı gelecek. Geri almak için: sudo scripts/uninstall.sh"
else
  echo
  echo "Ekran yöneticisi değiştirilmedi. Denemek için:"
  echo "  sudo systemctl stop lightdm && sudo systemctl start greetd"
  echo "Kalıcı yapmak için: sudo $0 --enable --no-deps"
fi

say "Çalışma zamanı araçları"
runtime_missing=()
for p in "${runtime_pkgs[@]}"; do
  if [[ "$(dpkg-query -W -f='${Status}' "$p" 2>/dev/null || true)" != "install ok installed" ]]; then
    runtime_missing+=("$p")
  fi
done
if (( ${#runtime_missing[@]} > 0 )); then
  for p in "${runtime_missing[@]}"; do
    echo "Eksik çalışma zamanı paketi: $p"
  done
else
  echo "Çalışma zamanı paketleri tam."
fi

[[ -d $backup ]] && echo "Yedekler: $backup"
if old_names_present; then
  echo
  echo "Eski pt35 dosyaları duruyor. Cihazı yeniden başlatıp giriş yaptıktan sonra: sudo scripts/install.sh --eski-temizle"
fi
say "Bitti"
