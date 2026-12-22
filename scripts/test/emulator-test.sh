#!/usr/bin/env bash
# End-to-end test of konsolos-emulator: no internet, and the real home folder is not used.
set -euo pipefail

here="$(cd -- "$(dirname -- "$0")" && pwd)"
root="$(cd -- "$here/../.." && pwd)"
emu="$root/system/bin/konsolos-emulator"
[[ -f $emu ]] || { echo "emulator-test: konsolos-emulator not found" >&2; exit 1; }
for tool in python3 gcc curl; do
  command -v "$tool" >/dev/null 2>&1 || { echo "emulator-test: $tool not found" >&2; exit 1; }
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

fail() { echo "FAILED: $*" >&2; exit 1; }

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

# --- fake core -------------------------------------------------------------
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

gcc -shared -fPIC -O1 -o "$work/core.so" "$work/core.c" || fail "could not build the fake core"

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

# --- contents: core archives and .info files -------------------------------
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

# info.zip is packed from the file system in one pass, so no name appears twice.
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

# --- fake server: 127.0.0.1:0, writes its port to a file -------------------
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
  fail "the fake server did not start"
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

# --- 0) data folder: XDG_DATA_HOME is ignored ------------------------------
out="$(env -u KONSOLOS_DATA_DIR XDG_DATA_HOME="$work/xdg" "$emu" liste)"
grep -qF "$work/home/.local/share/konsolos/retro/cores" <<<"$out" \
  || fail "wrong data folder (XDG_DATA_HOME may be in use)"

# --- 1) kur temel (install basic) ---------------------------------------------------------
mkdir -p "$KONSOLOS_CONFIG_DIR"
printf '{"nes": "nestopia"}\n' > "$config_file"
emu_run --evet kur temel || fail "kur temel failed"
for core in fceumm snes9x gambatte mgba genesis_plus_gx pcsx_rearmed; do
  [[ -f "$cores/${core}_libretro.so" ]] || fail "$core was not installed"
  [[ -f "$cores/${core}_libretro.info" ]] || fail "$core .info was not installed"
done

for folder in nes gb gbc psx; do
  [[ -d "$KONSOLOS_GAMES_DIR/$folder" ]] || fail "the game folder $folder was not created"
done

count="$(grep -c 'gambatte_libretro.so.zip' "$log_file" || true)"
[[ $count -eq 1 ]] || fail "gambatte was downloaded $count times (expected 1)"

python3 - "$config_file" <<'PY' || fail "cores.json is not as expected"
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

# --- 2) merging the tsv: a reinstall does not lose gbc ---------------------
rm -f "$cores/gambatte_libretro.so"
emu_run --evet kur gb || fail "kur gb (again) failed"
systems="$(awk -F'\t' '$1 == "gambatte" { print $2 }' "$tsv")"
[[ $systems == *gb* ]] || fail "the tsv lost gb: $systems"
[[ $systems == *gbc* ]] || fail "the tsv lost gbc: $systems"

# --- 3) list, status and BIOS (.info) --------------------------------------
out="$(emu_run liste)"
grep -q "fceumm" <<<"$out" || fail "liste does not show fceumm"
grep -q "kurulu" <<<"$out" || fail "liste does not show the state"
grep -q "ticari değil" <<<"$out" || fail "liste has no licence note"
grep -q "kaynaktan" <<<"$out" || fail "liste does not show source builds"
grep -q "^nes" <<<"$out" || fail "liste does not start with the short id"
grep -q "^a2600" <<<"$out" || fail "liste does not show the short id a2600"
printf '%s\n' "$out" > "$work/list.txt"
python3 - "$work/list.txt" <<'PY' || fail "a line of liste is wider than 80 columns"
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    for line in handle:
        text = line.rstrip("\n")
        if len(text) > 80:
            print(text, file=sys.stderr)
            sys.exit(1)
PY

out="$(emu_run durum)"
grep -q "gambatte" <<<"$out" || fail "durum does not show gambatte"
grep -q "gb,gbc" <<<"$out" || fail "durum does not show the shared core"
grep -q "gb_bios.bin" <<<"$out" || fail "durum does not show the BIOS file from .info"

out="$(emu_run bios)"
grep -q "gb_bios.bin" <<<"$out" || fail "bios does not list from the .info file"
grep -q "isteğe bağlı" <<<"$out" || fail "bios does not show \"optional\""
grep -q "disksys.rom" <<<"$out" || fail "bios does not show the required file"
grep -q "gerekli" <<<"$out" || fail "bios does not show \"required\""
if grep -q "7800 BIOS" <<<"$out"; then
  fail "the prosystem BIOS is still in the catalogue"
fi

# --- 4) --dry-run changes nothing ------------------------------------------
before="$(snapshot)"
requests_before="$(wc -l < "$log_file")"
emu_run --kuru kur hepsi >"$work/dry-run.log" 2>&1 || fail "--kuru failed"
after="$(snapshot)"
[[ $before == "$after" ]] || fail "--kuru changed files"
requests_after="$(wc -l < "$log_file")"
[[ $requests_before -eq $requests_after ]] || fail "--kuru downloaded something"

# --- 5) a failed download keeps the old version ----------------------------
old_sha="$(sha256sum "$cores/fceumm_libretro.so" | cut -d' ' -f1)"
mkdir -p "$srv/partial"
for f in "$srv"/*.zip; do
  name="$(basename "$f")"
  if [[ $name == fceumm_libretro.so.zip ]]; then
    continue
  fi
  ln -sf "$f" "$srv/partial/$name"
done
set +e
KONSOLOS_CEKIRDEK_URL="$base/partial" "$emu" --evet guncelle >"$work/guncelle.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "the update exited with $rc (expected 1)"
grep -q "fceumm" "$work/guncelle.log" || fail "the update did not report the error"
new_sha="$(sha256sum "$cores/fceumm_libretro.so" | cut -d' ' -f1)"
[[ $old_sha == "$new_sha" ]] || fail "a failed download damaged the old version"

# --- 6) broken archives, wrong architecture, missing members ---------------
printf 'this is not a zip\n' > "$srv/nestopia_libretro.so.zip"
set +e
emu_run --evet kur nestopia >"$work/nestopia-broken.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "a broken archive was accepted (code $rc)"
[[ ! -e "$cores/nestopia_libretro.so" ]] || fail "a broken archive was installed"

make_zip "$srv/nestopia_libretro.so.zip" "$work/wrong.so:nestopia_libretro.so"
set +e
emu_run --evet kur nestopia >"$work/nestopia-arch.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "the wrong architecture was accepted (code $rc)"
[[ ! -e "$cores/nestopia_libretro.so" ]] || fail "the wrong architecture was installed"

make_zip "$srv/nestopia_libretro.so.zip" "-:README.txt"
set +e
emu_run --evet kur nestopia >"$work/nestopia-partial.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "an archive without the core was accepted (code $rc)"
[[ ! -e "$cores/nestopia_libretro.so" ]] || fail "an archive without the core was installed"

make_zip "$srv/nestopia_libretro.so.zip" "$work/core.so:nestopia_libretro.so"
emu_run --evet kur nestopia >"$work/nestopia.log" 2>&1 || fail "nestopia could not be installed"
[[ -f "$cores/nestopia_libretro.so" ]] || fail "the nestopia file is missing"

# --- 7) a core installed by hand is kept -----------------------------------
cp "$work/core.so" "$cores/mesen_libretro.so"
set +e
out="$(emu_run kaldir mesen 2>&1)"
set -e
[[ -f "$cores/mesen_libretro.so" ]] || fail "the core installed by hand was deleted"
grep -qi "elle" <<<"$out" || fail "the core installed by hand was not reported"

# --- 8) a shared core: gb goes, gbc stays ----------------------------------
emu_run --evet kaldir gb || fail "kaldir gb failed"
[[ -f "$cores/gambatte_libretro.so" ]] || fail "gambatte was deleted too early"
python3 - "$config_file" <<'PY' || fail "the preference for gb was not dropped"
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    data = json.load(handle)
assert "gb" not in data, data
PY
emu_run --evet kaldir gbc || fail "kaldir gbc failed"
[[ ! -e "$cores/gambatte_libretro.so" ]] || fail "gambatte was not deleted"

# --- 9) a failed core writes no preference ---------------------------------
printf 'this is not a zip\n' > "$srv/gpsp_libretro.so.zip"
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
emu_run --evet kur gpsp >"$work/gpsp-failed.log" 2>&1
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "the failed gpsp install exited with $rc (expected 1)"
after="$(sha256sum "$config_file" | cut -d' ' -f1)"
[[ $before == "$after" ]] || fail "a failed core wrote a preference"

# --- 10) a path traversal member is not written outside --------------------
make_zip "$srv/gpsp_libretro.so.zip" "$work/core.so:gpsp_libretro.so" "-:../escaped.txt"
emu_run --evet kur gpsp >"$work/gpsp.log" 2>&1 || fail "gpsp could not be installed"
[[ -f "$cores/gpsp_libretro.so" ]] || fail "the gpsp file is missing"
for candidate in "$work/escaped.txt" "$KONSOLOS_DATA_DIR/escaped.txt" "$cores/escaped.txt" "$work/home/escaped.txt"; do
  [[ ! -e $candidate ]] || fail "a path traversal was written: $candidate"
done

# --- 11) a broken cores.json is kept byte for byte --------------------------
printf '{"nes": "nestopia",\n' > "$config_file"
before="$(sha256sum "$config_file" | cut -d' ' -f1)"
set +e
out="$(emu_run --evet kur nestopia 2>&1)"
rc=$?
set -e
[[ $rc -eq 0 ]] || fail "a broken cores.json stopped the install (code $rc)"
after="$(sha256sum "$config_file" | cut -d' ' -f1)"
[[ $before == "$after" ]] || fail "a broken cores.json was changed"
grep -q "cores.json okunamadı" <<<"$out" || fail "a broken cores.json was not reported"

# --- 12) refusing root -----------------------------------------------------
if [[ $EUID -eq 0 ]]; then
  set +e
  out="$(env -u KONSOLOS_EMULATOR_ROOT_IZIN "$emu" liste 2>&1)"
  rc=$?
  set -e
  [[ $rc -eq 2 ]] || fail "refusing root exited with $rc (expected 2)"
  grep -qi "sudo gerekmez" <<<"$out" || fail "no message about refusing root"
fi

# --- 13) cores built from source -------------------------------------------
out="$(emu_run --kuru kur hepsi 2>&1)"
for core in mupen64plus_next flycast ppsspp; do
  if grep -q "$core" <<<"$out"; then
    fail "hepsi contains $core"
  fi
done

emu_run klasorler >/dev/null || fail "klasorler failed"
for folder in n64 dreamcast psp; do
  [[ -d "$KONSOLOS_GAMES_DIR/$folder" ]] || fail "the folder $folder was not created"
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
PATH="$src_bin:$PATH" emu_run --evet kur n64 >"$work/n64.log" 2>&1 || fail "kur n64 failed"
[[ -f "$cores/mupen64plus_next_libretro.so" ]] || fail "mupen64plus_next was not installed"
grep -q 'make .*platform=unix-rpi5_64' "$source_log" || fail "mupen's platform argument did not reach make"
grep -q 'FORCE_GLES3=1' "$source_log" || fail "mupen's FORCE_GLES3 did not reach make"
grep -q 'git clone .*--recurse-submodules.*--shallow-submodules' "$source_log" \
  || fail "the source clone does not use submodules"

: > "$source_log"
set +e
out="$(PATH="$glbin:$src_bin:$PATH" emu_run --evet kur flycast 2>&1)"
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "a core linked to libGL was accepted (code $rc)"
grep -q "masaüstü OpenGL ile derlenmiş" <<<"$out" || fail "no message about refusing libGL"
[[ ! -e "$cores/flycast_libretro.so" ]] || fail "a libGL core was installed"
grep -q -- '-DUSE_GLES=ON' "$source_log" || fail "flycast's GLES argument did not reach cmake"

: > "$source_log"
set +e
out="$(FAKE_GPP_FAIL_GLES=1 PATH="$src_bin:$PATH" emu_run --evet kur psp 2>&1)"
rc=$?
set -e
[[ $rc -eq 1 ]] || fail "a missing GLES header was accepted (code $rc)"
grep -q 'libgles-dev' <<<"$out" || fail "the package of the missing header was not reported"
[[ ! -e "$cores/ppsspp_libretro.so" ]] || fail "ppsspp was installed without the header"

: > "$source_log"
PATH="$src_bin:$PATH" emu_run --evet kur flycast >"$work/flycast.log" 2>&1 || fail "kur flycast failed"
[[ -f "$cores/flycast_libretro.so" ]] || fail "flycast was not installed"
grep -q -- '-DUSE_GLES=ON' "$source_log" || fail "flycast's GLES argument did not reach cmake"

: > "$source_log"
PATH="$src_bin:$PATH" emu_run --evet kur psp >"$work/psp.log" 2>&1 || fail "kur psp failed"
[[ -f "$cores/ppsspp_libretro.so" ]] || fail "ppsspp was not installed"
grep -q -- '-DUSING_GLES2=ON' "$source_log" || fail "ppsspp's GLES argument did not reach cmake"
[[ -f "$KONSOLOS_DATA_DIR/system/PPSSPP/asset.txt" ]] || fail "the PPSSPP assets were not copied"

emu_run --evet kaldir psp >"$work/kaldir-psp.log" 2>&1 || fail "kaldir psp failed"
[[ -f "$KONSOLOS_DATA_DIR/system/PPSSPP/asset.txt" ]] || fail "kaldir deleted the PPSSPP assets"
grep -q "PPSSPP" "$work/kaldir-psp.log" || fail "kaldir did not mention the PPSSPP folder"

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

# --- 15) the catalogue read by konsolos-retro's Emulators screen -----------
emu_run --yes install gb gbc >/dev/null 2>&1 || fail "install gb gbc failed"
out="$(emu_run catalogue)"
awk -F'\t' 'NF != 7 { print; bad = 1 } END { exit bad }' <<<"$out" || fail "a catalogue line does not have 7 fields"
[[ -z "$(cut -f1 <<<"$out" | sort | uniq -d)" ]] || fail "the catalogue lists a core twice"
grep -qP '^gambatte\tgb,gbc\tGame Boy,Game Boy Color\t\d+\tinstalled\t0\t-$' <<<"$out" || fail "the catalogue does not show gambatte as installed"
grep -qP '^stella2014\ta2600\t.*\tavailable\t0\t' <<<"$out" || fail "the catalogue does not show stella2014 as available"
# nestopia is installed: NES counts as installed without its default core.
grep -qP '^fceumm\tnes\t.*\tinstalled\t0\t' <<<"$out" || fail "the catalogue does not see the other NES core"
grep -qP '^ppsspp\tpsp\t.*\t1\t' <<<"$out" || fail "the catalogue does not mark source builds"
cp "$work/core.so" "$cores/handy_libretro.so"
out="$(emu_run catalogue)"
grep -qP '^handy\tlynx\t.*\tother\t' <<<"$out" || fail "the catalogue does not tell a core installed by hand"
rm -f "$cores/handy_libretro.so"

# A language without a catalogue gets English.
out="$(KONSOLOS_LANG=de emu_run help)"
grep -q "^Usage:" <<<"$out" || fail "the fallback is not English"
# No Turkish letter may slip into the English output.
out="$(emu_run help; emu_run list; emu_run status; emu_run folders)"
if grep -q '[ığşİĞŞ]' <<<"$out"; then
  fail "Turkish text in the English output"
fi

echo "emulator-test: ok"
