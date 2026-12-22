#!/usr/bin/env bash
# konsolos-emulator uçtan uca testi: İnternet yok, gerçek ev dizini kullanılmaz.
set -euo pipefail

here="$(cd -- "$(dirname -- "$0")" && pwd)"
root="$(cd -- "$here/../.." && pwd)"
emu="$root/system/bin/konsolos-emulator"
[[ -f $emu ]] || { echo "emulator-test: konsolos-emulator bulunamadı" >&2; exit 1; }
for tool in python3 gcc curl; do
  command -v "$tool" >/dev/null 2>&1 || { echo "emulator-test: $tool yok" >&2; exit 1; }
done

work="$(mktemp -d)"
srv_pid=""
cleanup() {
  if [[ -n $srv_pid ]]; then
    kill "$srv_pid" 2>/dev/null || true
    wait "$srv_pid" 2>/dev/null || true
  fi
  rm -rf -- "$work"
}
trap cleanup EXIT

fail() { echo "BAŞARISIZ: $*" >&2; exit 1; }

export HOME="$work/home"
mkdir -p "$HOME"
export KONSOLOS_DATA_DIR="$work/data"
export KONSOLOS_GAMES_DIR="$work/games"
export KONSOLOS_CONFIG_DIR="$work/config"
export KONSOLOS_EMULATOR_ROOT_IZIN=1
# The checks below use the earlier Turkish commands and the Turkish messages, which
# must keep working. The English ones are checked at the end.
export KONSOLOS_LANG=tr

cores="$KONSOLOS_DATA_DIR/cores"
config_file="$KONSOLOS_CONFIG_DIR/cores.json"
tsv="$cores/.konsolos-emulator.tsv"

# --- sahte çekirdek -------------------------------------------------------
cat > "$work/core.c" <<'C'
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static char *log_buffer;

unsigned retro_api_version(void)
{
    return 1;
}

const char *retro_get_system_info_name(void)
{
    return "konsolos test";
}

void *retro_test_alloc(unsigned size)
{
    log_buffer = (char *)malloc(size);
    if (log_buffer)
        memset(log_buffer, 0, size);
    return log_buffer;
}

void retro_test_free(void)
{
    free(log_buffer);
    log_buffer = 0;
}
C

gcc -shared -fPIC -O1 -o "$work/core.so" "$work/core.c" || fail "sahte çekirdek derlenemedi"

case "$(uname -m)" in
  x86_64|amd64) bad_machine=183 ;;
  aarch64|arm64) bad_machine=62 ;;
  *) bad_machine=3 ;;
esac

python3 - "$work/core.so" "$work/wrong.so" "$bad_machine" <<'PY'
import sys

src, dst, machine = sys.argv[1], sys.argv[2], int(sys.argv[3])
with open(src, "rb") as handle:
    data = bytearray(handle.read())
data[18:20] = machine.to_bytes(2, "little")
with open(dst, "wb") as handle:
    handle.write(data)
PY

cat > "$work/mkzip.py" <<'PY'
import sys
import zipfile

out = sys.argv[1]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
    for pair in sys.argv[2:]:
        source, name = pair.split(":", 1)
        if source == "-":
            archive.writestr(name, b"")
        else:
            archive.write(source, name)
PY

make_zip() {
  python3 "$work/mkzip.py" "$@"
}

# --- içerik: çekirdek arşivleri ve .info dosyaları -----------------------
srv="$work/srv"
mkdir -p "$srv"

test_cores="fceumm snes9x gambatte mgba genesis_plus_gx pcsx_rearmed nestopia gpsp"
for core in $test_cores; do
  make_zip "$srv/${core}_libretro.so.zip" "$work/core.so:${core}_libretro.so"
done

infos="$work/infos"
mkdir -p "$infos/info"
for core in $test_cores; do
  printf 'display_name = "test %s"\n' "$core" > "$infos/info/${core}_libretro.info"
done
{
  printf 'display_name = "test fceumm"\n'
  printf 'firmware_count = 1\n'
  printf 'firmware0_desc = "Famicom Disk System BIOS"\n'
  printf 'firmware0_path = "disksys.rom"\n'
  printf 'firmware0_opt = "false"\n'
} > "$infos/info/fceumm_libretro.info"
{
  printf 'display_name = "test gambatte"\n'
  printf 'firmware_count = 1\n'
  printf 'firmware0_desc = "Game Boy BIOS"\n'
  printf 'firmware0_path = "gb_bios.bin"\n'
  printf 'firmware0_opt = "true"\n'
} > "$infos/info/gambatte_libretro.info"

# info.zip tek geçişte, dosya sisteminden paketlenir: yinelenen ad olmaz.
python3 - "$srv/info.zip" "$infos" <<'PY'
import os
import sys
import zipfile

out, root = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
    for base, dirs, files in os.walk(root):
        dirs.sort()
        for name in sorted(files):
            full = os.path.join(base, name)
            archive.write(full, os.path.relpath(full, root))
PY

# --- sahte sunucu: 127.0.0.1:0, port dosyasına yazılır --------------------
cat > "$work/server.py" <<'PY'
import http.server
import os
import socketserver
import sys

ROOT = sys.argv[1]
PORT_FILE = sys.argv[2]
LOG_PATH = sys.argv[3]


class Server(socketserver.TCPServer):
    allow_reuse_address = True


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def log_message(self, fmt, *args):
        with open(LOG_PATH, "a", encoding="utf-8") as handle:
            handle.write("%s %s\n" % (self.path, fmt % args))


with Server(("127.0.0.1", 0), Handler) as httpd:
    port = httpd.server_address[1]
    tmp = PORT_FILE + ".tmp"
    with open(tmp, "w", encoding="utf-8") as handle:
        handle.write("%d\n" % port)
        handle.flush()
        os.fsync(handle.fileno())
    os.replace(tmp, PORT_FILE)
    httpd.serve_forever()
PY

port_file="$work/port"
log_file="$work/server.log"
server_err="$work/server.err"
: > "$log_file"
: > "$server_err"
python3 "$work/server.py" "$srv" "$port_file" "$log_file" 2>"$server_err" &
srv_pid=$!
port=""
for ((i = 0; i < 50; i++)); do
  if [[ -s $port_file ]]; then
    port="$(cat "$port_file")"
    break
  fi
  if ! kill -0 "$srv_pid" 2>/dev/null; then
    break
  fi
  sleep 0.1
done
if [[ -z $port ]]; then
  cat "$server_err" >&2 || true
  fail "sahte sunucu açılmadı"
fi
base="http://127.0.0.1:$port"

export KONSOLOS_CEKIRDEK_URL="$base"
export KONSOLOS_INFO_URL="$base/info.zip"

emu_run() {
  KONSOLOS_EMULATOR_ROOT_IZIN=1 "$emu" "$@"
}

snapshot() {
  find "$KONSOLOS_DATA_DIR" "$KONSOLOS_CONFIG_DIR" -type f -print0 2>/dev/null \
    | sort -z | xargs -0 -r sha256sum
}

# --- 0) veri dizini kuralı: XDG_DATA_HOME yok sayılır --------------------
out="$(env -u KONSOLOS_DATA_DIR XDG_DATA_HOME="$work/xdg" "$emu" liste)"
grep -qF "$work/home/.local/share/konsolos/retro/cores" <<<"$out" \
  || fail "veri dizini kuralı yanlış (XDG_DATA_HOME kullanılıyor olabilir)"

# --- 1) kur temel ---------------------------------------------------------
mkdir -p "$KONSOLOS_CONFIG_DIR"
printf '{"nes": "nestopia"}\n' > "$config_file"
emu_run --evet kur temel || fail "kur temel başarısız"
for core in fceumm snes9x gambatte mgba genesis_plus_gx pcsx_rearmed; do
  [[ -f "$cores/${core}_libretro.so" ]] || fail "$core kurulmadı"
  [[ -f "$cores/${core}_libretro.info" ]] || fail "$core .info kurulmadı"
done

count="$(grep -c 'gambatte_libretro.so.zip' "$log_file" || true)"
[[ $count -eq 1 ]] || fail "gambatte $count kez indirildi (1 bekleniyordu)"

python3 - "$config_file" <<'PY' || fail "cores.json beklendiği gibi değil"
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    data = json.load(handle)
assert data["nes"] == "nestopia", data
assert data["gb"] == "gambatte", data
assert data["gbc"] == "gambatte", data
assert data["gba"] == "mgba", data
assert data["md"] == "genesis_plus_gx", data
PY

# --- 2) tsv birleştirme: yeniden kurulum gbc'yi düşürmez ------------------
rm -f "$cores/gambatte_libretro.so"
emu_run --evet kur gb || fail "kur gb (yeniden) başarısız"
systems="$(awk -F'\t' '$1 == "gambatte" { print $2 }' "$tsv")"
[[ $systems == *gb* ]] || fail "tsv gb kaybetti: $systems"
[[ $systems == *gbc* ]] || fail "tsv gbc kaybetti: $systems"

# --- 3) liste, durum ve BIOS (.info) -------------------------------------
out="$(emu_run liste)"
grep -q "fceumm" <<<"$out" || fail "liste fceumm göstermiyor"
grep -q "kurulu" <<<"$out" || fail "liste durum göstermiyor"
grep -q "ticari değil" <<<"$out" || fail "liste lisans notu yok"
grep -q "kaynaktan" <<<"$out" || fail "liste kaynaktan derlemeyi göstermiyor"
grep -q "^nes" <<<"$out" || fail "liste kısa kimliği ilk sütunda göstermiyor"
grep -q "^a2600" <<<"$out" || fail "liste a2600 kısa kimliğini göstermiyor"
printf '%s\n' "$out" > "$work/liste.txt"
python3 - "$work/liste.txt" <<'PY' || fail "liste satırı 80 sütunu aşıyor"
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    for line in handle:
        text = line.rstrip("\n")
        if len(text) > 80:
            print(text, file=sys.stderr)
            sys.exit(1)
PY

out="$(emu_run durum)"
grep -q "gambatte" <<<"$out" || fail "durum gambatte göstermiyor"
grep -q "gb,gbc" <<<"$out" || fail "durum ortak çekirdeği göstermiyor"
grep -q "gb_bios.bin" <<<"$out" || fail "durum BIOS dosyasını .info'dan göstermiyor"

out="$(emu_run bios)"
grep -q "gb_bios.bin" <<<"$out" || fail "bios .info dosyasından listelemiyor"
grep -q "isteğe bağlı" <<<"$out" || fail "bios isteğe bağlı göstermiyor"
grep -q "disksys.rom" <<<"$out" || fail "bios gerekli dosyayı göstermiyor"
grep -q "gerekli" <<<"$out" || fail "bios gerekli göstermiyor"
if grep -q "7800 BIOS" <<<"$out"; then
  fail "prosystem BIOS katalogda kaldı"
fi

# --- 4) --kuru hiçbir şeyi değiştirmez -----------------------------------
before="$(snapshot)"
requests_before="$(wc -l < "$log_file")"
emu_run --kuru kur hepsi >"$work/kuru.log" 2>&1 || fail "--kuru başarısız"
after="$(snapshot)"
[[ $before == "$after" ]] || fail "--kuru dosyaları değiştirdi"
requests_after="$(wc -l < "$log_file")"
[[ $requests_before -eq $requests_after ]] || fail "--kuru indirme yaptı"

# --- 5) başarısız indirme eski sürümü korur ------------------------------
old_sha="$(sha256sum "$cores/fceumm_libretro.so" | cut -d' ' -f1)"
mkdir -p "$srv/eksik"
for f in "$srv"/*.zip; do
  name="$(basename "$f")"
  if [[ $name == fceumm_libretro.so.zip ]]; then
    continue
  fi
  ln -sf "$f" "$srv/eksik/$name"
done
set +e
KONSOLOS_CEKIRDEK_URL="$base/eksik" "$emu" --evet guncelle >"$work/guncelle.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "güncelleme çıkış kodu $rc (1 bekleniyordu)"
grep -q "fceumm" "$work/guncelle.log" || fail "güncelleme hatayı bildirmedi"
new_sha="$(sha256sum "$cores/fceumm_libretro.so" | cut -d' ' -f1)"
[[ $old_sha == "$new_sha" ]] || fail "başarısız indirme eski sürümü bozdu"

# --- 6) bozuk, yanlış mimari ve eksik üyeli arşivler ---------------------
printf 'bu bir zip değil\n' > "$srv/nestopia_libretro.so.zip"
set +e
emu_run --evet kur nestopia >"$work/nestopia-bozuk.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "bozuk arşiv kabul edildi (kod $rc)"
[[ ! -e "$cores/nestopia_libretro.so" ]] || fail "bozuk arşiv kuruldu"

make_zip "$srv/nestopia_libretro.so.zip" "$work/wrong.so:nestopia_libretro.so"
set +e
emu_run --evet kur nestopia >"$work/nestopia-mimari.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "yanlış mimari kabul edildi (kod $rc)"
[[ ! -e "$cores/nestopia_libretro.so" ]] || fail "yanlış mimari kuruldu"

make_zip "$srv/nestopia_libretro.so.zip" "-:README.txt"
set +e
emu_run --evet kur nestopia >"$work/nestopia-eksik.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "eksik üyeli arşiv kabul edildi (kod $rc)"
[[ ! -e "$cores/nestopia_libretro.so" ]] || fail "eksik üyeli arşiv kuruldu"

make_zip "$srv/nestopia_libretro.so.zip" "$work/core.so:nestopia_libretro.so"
emu_run --evet kur nestopia >"$work/nestopia.log" 2>&1 || fail "nestopia kurulamadı"
[[ -f "$cores/nestopia_libretro.so" ]] || fail "nestopia dosyası yok"

# --- 7) elle kurulmuş çekirdek korunur ------------------------------------
cp "$work/core.so" "$cores/mesen_libretro.so"
set +e
out="$(emu_run kaldir mesen 2>&1)"
set -e
[[ -f "$cores/mesen_libretro.so" ]] || fail "elle kurulan çekirdek silindi"
grep -qi "elle" <<<"$out" || fail "elle kurulan çekirdek bildirilmedi"

# --- 8) paylaşılan çekirdek: gb gider, gbc kalır -------------------------
emu_run --evet kaldir gb || fail "kaldir gb başarısız"
[[ -f "$cores/gambatte_libretro.so" ]] || fail "gambatte erken silindi"
python3 - "$config_file" <<'PY' || fail "gb tercihi düşmedi"
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    data = json.load(handle)
assert "gb" not in data, data
PY
emu_run --evet kaldir gbc || fail "kaldir gbc başarısız"
[[ ! -e "$cores/gambatte_libretro.so" ]] || fail "gambatte silinmedi"

# --- 9) başarısız çekirdek tercih yazmaz ----------------------------------
printf 'bu bir zip değil\n' > "$srv/gpsp_libretro.so.zip"
python3 - "$config_file" <<'PY'
import json
import sys

path = sys.argv[1]
with open(path, encoding="utf-8") as handle:
    data = json.load(handle)
data.pop("gba", None)
with open(path, "w", encoding="utf-8") as handle:
    json.dump(data, handle, ensure_ascii=False)
    handle.write("\n")
PY
before="$(sha256sum "$config_file" | cut -d' ' -f1)"
set +e
emu_run --evet kur gpsp >"$work/gpsp-basarisiz.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "başarısız gpsp çıkış kodu $rc (1 bekleniyordu)"
after="$(sha256sum "$config_file" | cut -d' ' -f1)"
[[ $before == "$after" ]] || fail "başarısız çekirdek tercih yazdı"

# --- 10) yol aşımı üyesi dışarı yazılmaz ----------------------------------
make_zip "$srv/gpsp_libretro.so.zip" "$work/core.so:gpsp_libretro.so" "-:../kacak.txt"
emu_run --evet kur gpsp >"$work/gpsp.log" 2>&1 || fail "gpsp kurulamadı"
[[ -f "$cores/gpsp_libretro.so" ]] || fail "gpsp dosyası yok"
for candidate in "$work/kacak.txt" "$KONSOLOS_DATA_DIR/kacak.txt" "$cores/kacak.txt" "$work/home/kacak.txt"; do
  [[ ! -e $candidate ]] || fail "yol aşımı yazıldı: $candidate"
done

# --- 11) bozuk cores.json bayt bayt korunur ------------------------------
printf '{"nes": "nestopia",\n' > "$config_file"
before="$(sha256sum "$config_file" | cut -d' ' -f1)"
set +e
out="$(emu_run --evet kur nestopia 2>&1)"
rc=$?
set -e
[[ $rc -eq 0 ]] || fail "bozuk cores.json kurulumu düşürdü (kod $rc)"
after="$(sha256sum "$config_file" | cut -d' ' -f1)"
[[ $before == "$after" ]] || fail "bozuk cores.json değiştirildi"
grep -q "cores.json okunamadı" <<<"$out" || fail "bozuk cores.json bildirilmedi"

# --- 12) root reddi ------------------------------------------------------
if [[ $EUID -eq 0 ]]; then
  set +e
  out="$(env -u KONSOLOS_EMULATOR_ROOT_IZIN "$emu" liste 2>&1)"
  rc=$?
  set -e
  [[ $rc -eq 2 ]] || fail "root reddi çıkış kodu $rc (2 bekleniyordu)"
  grep -qi "sudo gerekmez" <<<"$out" || fail "root reddi iletisi yok"
fi

# --- 13) kaynaktan derlenen çekirdekler ---------------------------------
out="$(emu_run --kuru kur hepsi 2>&1)"
for core in mupen64plus_next flycast ppsspp; do
  if grep -q "$core" <<<"$out"; then
    fail "hepsi $core içeriyor"
  fi
done

emu_run klasorler >/dev/null || fail "klasorler başarısız"
for folder in n64 dreamcast psp; do
  [[ -d "$KONSOLOS_GAMES_DIR/$folder" ]] || fail "$folder klasörü oluşmadı"
done

src_bin="$work/fakebin"
mkdir -p "$src_bin"
cat > "$src_bin/git" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
printf 'git %s\n' "$*" >> "${FAKE_LOG:?}"
if [[ ${1:-} == clone ]]; then
  dir="${@: -1}"
  mkdir -p "$dir"
  printf 'all:\n\t@true\n' > "$dir/Makefile"
  mkdir -p "$dir/assets"
  printf 'test\n' > "$dir/assets/asset.txt"
fi
exit 0
SH
cat > "$src_bin/g++" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
input="$(cat)"
printf 'g++ %s\n' "$*" >> "${FAKE_LOG:-/dev/null}"
if [[ ${FAKE_GPP_FAIL_GLES:-0} == 1 && $input == *"GLES3/gl3.h"* ]]; then
  exit 1
fi
exit 0
SH
cat > "$src_bin/make" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
printf 'make %s\n' "$*" >> "${FAKE_LOG:?}"
dir=""
prev=""
for arg in "$@"; do
  if [[ $prev == -C ]]; then
    dir="$arg"
  fi
  prev="$arg"
done
[[ -n $dir ]] || exit 1
dir="${dir%/.}"
core="$(basename "$dir")"
cp -f "${FAKE_CORE:?}" "$dir/${core}_libretro.so"
exit 0
SH
cat > "$src_bin/cmake" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
printf 'cmake %s\n' "$*" >> "${FAKE_LOG:?}"
if [[ ${1:-} == --build ]]; then
  build="${2:-}"
  [[ -n $build ]] || exit 1
  core="$(basename "$(dirname "$build")")"
  cp -f "${FAKE_CORE:?}" "$build/${core}_libretro.so"
  exit 0
fi
build=""
prev=""
for arg in "$@"; do
  if [[ $prev == -B ]]; then
    build="$arg"
  fi
  prev="$arg"
done
[[ -n $build ]] || exit 1
mkdir -p "$build"
exit 0
SH
chmod +x "$src_bin/git" "$src_bin/g++" "$src_bin/make" "$src_bin/cmake"

glbin="$work/fakegl"
mkdir -p "$glbin"
cat > "$glbin/readelf" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
printf ' 0x0000000000000001 (NEEDED) Shared library: [libGL.so.1]\n'
exit 0
SH
chmod +x "$glbin/readelf"

source_log="$work/source.log"
: > "$source_log"
export FAKE_LOG="$source_log"
export FAKE_CORE="$work/core.so"

: > "$source_log"
PATH="$src_bin:$PATH" emu_run --evet kur n64 >"$work/n64.log" 2>&1 || fail "kur n64 başarısız"
[[ -f "$cores/mupen64plus_next_libretro.so" ]] || fail "mupen64plus_next kurulmadı"
grep -q 'make .*platform=unix-rpi5_64' "$source_log" || fail "mupen platform argümanı make'e ulaşmadı"
grep -q 'FORCE_GLES3=1' "$source_log" || fail "mupen FORCE_GLES3 make'e ulaşmadı"
grep -q 'git clone .*--recurse-submodules.*--shallow-submodules' "$source_log" \
  || fail "kaynaktan klon alt modülleri kullanmıyor"

: > "$source_log"
set +e
out="$(PATH="$glbin:$src_bin:$PATH" emu_run --evet kur flycast 2>&1)"
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "libGL bağlı çekirdek kabul edildi (kod $rc)"
grep -q "masaüstü OpenGL ile derlenmiş" <<<"$out" || fail "libGL reddi iletisi yok"
[[ ! -e "$cores/flycast_libretro.so" ]] || fail "libGL çekirdek kuruldu"
grep -q -- '-DUSE_GLES=ON' "$source_log" || fail "flycast GLES argümanı cmake'e ulaşmadı"

: > "$source_log"
set +e
out="$(FAKE_GPP_FAIL_GLES=1 PATH="$src_bin:$PATH" emu_run --evet kur psp 2>&1)"
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "eksik GLES başlığı kabul edildi (kod $rc)"
grep -q 'libgles-dev' <<<"$out" || fail "eksik başlık paketi bildirilmedi"
[[ ! -e "$cores/ppsspp_libretro.so" ]] || fail "eksik başlıkla ppsspp kuruldu"

: > "$source_log"
PATH="$src_bin:$PATH" emu_run --evet kur flycast >"$work/flycast.log" 2>&1 || fail "kur flycast başarısız"
[[ -f "$cores/flycast_libretro.so" ]] || fail "flycast kurulmadı"
grep -q -- '-DUSE_GLES=ON' "$source_log" || fail "flycast GLES argümanı cmake'e ulaşmadı"

: > "$source_log"
PATH="$src_bin:$PATH" emu_run --evet kur psp >"$work/psp.log" 2>&1 || fail "kur psp başarısız"
[[ -f "$cores/ppsspp_libretro.so" ]] || fail "ppsspp kurulmadı"
grep -q -- '-DUSING_GLES2=ON' "$source_log" || fail "ppsspp GLES argümanı cmake'e ulaşmadı"
[[ -f "$KONSOLOS_DATA_DIR/system/PPSSPP/asset.txt" ]] || fail "PPSSPP varlıkları kopyalanmadı"

emu_run --evet kaldir psp >"$work/kaldir-psp.log" 2>&1 || fail "kaldir psp başarısız"
[[ -f "$KONSOLOS_DATA_DIR/system/PPSSPP/asset.txt" ]] || fail "kaldir PPSSPP varlıklarını sildi"
grep -q "PPSSPP" "$work/kaldir-psp.log" || fail "kaldir PPSSPP dizinini bildirmedi"

out="$(emu_run help)"
grep -q "^Kullanım:" <<<"$out" || fail "help is not translated"

# --- 14) English commands and messages --------------------------------------
export KONSOLOS_LANG=en
out="$(emu_run list)"
grep -q "^Folder" <<<"$out" || fail "list has no English header"
grep -q "non-commercial" <<<"$out" || fail "list has no English notes"
awk 'length($0) > 80 { print; bad = 1 } END { exit bad }' <<<"$out" || fail "list is wider than 80 columns"
emu_run --yes install fceumm >"$work/en.log" 2>&1 || fail "install fceumm failed"
grep -q "already installed" "$work/en.log" || fail "install is not in English"
out="$(emu_run --dry-run install all)"
grep -q "would install" <<<"$out" || fail "--dry-run is not in English"
out="$(emu_run status)"
grep -q "Game folders" <<<"$out" || fail "status is not in English"
out="$(emu_run bios)"
grep -q "BIOS files" <<<"$out" || fail "bios is not in English"
out="$(emu_run --yes remove fceumm)"
grep -q "removed: fceumm" <<<"$out" || fail "remove is not in English"
# A language without a catalogue gets English.
out="$(KONSOLOS_LANG=de emu_run help)"
grep -q "^Usage:" <<<"$out" || fail "the fallback is not English"
# No Turkish letter may slip into the English output.
out="$(emu_run help; emu_run list; emu_run status; emu_run folders)"
if grep -q '[ığşİĞŞ]' <<<"$out"; then
  fail "Turkish text in the English output"
fi

echo "emulator-test: ok"
