#!/usr/bin/env bash
# Refreshes i18n/konsolos.pot from the sources and merges it into every i18n/*.po.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
i18n="$root/i18n"
pot="$i18n/konsolos.pot"

die() { printf 'i18n-guncelle: %s\n' "$*" >&2; exit 1; }

# Locate a Qt tool: $<ENV>, PATH, /usr/lib/qt6/bin, qtpaths6 host bins.
find_tool() {
  local envvar="$1" name="$2" dir
  if [[ -n "${!envvar:-}" ]]; then
    [[ -x "${!envvar}" ]] || die "$envvar çalıştırılabilir değil: ${!envvar}"
    printf '%s\n' "${!envvar}"
    return 0
  fi
  if command -v "$name" >/dev/null 2>&1; then
    command -v "$name"
    return 0
  fi
  if [[ -x "/usr/lib/qt6/bin/$name" ]]; then
    printf '%s\n' "/usr/lib/qt6/bin/$name"
    return 0
  fi
  if command -v qtpaths6 >/dev/null 2>&1; then
    dir="$(qtpaths6 --query QT_HOST_BINS 2>/dev/null || true)"
    if [[ -n "$dir" && -x "$dir/$name" ]]; then
      printf '%s\n' "$dir/$name"
      return 0
    fi
  fi
  return 1
}

lupdate_bin="$(find_tool LUPDATE lupdate)" ||
  die "lupdate bulunamadı. Debian/Ubuntu: sudo apt install qt6-l10n-tools"
lconvert_bin="$(find_tool LCONVERT lconvert)" ||
  die "lconvert bulunamadı. Debian/Ubuntu: sudo apt install qt6-l10n-tools"

have_msgmerge=0
if command -v msgmerge >/dev/null 2>&1; then have_msgmerge=1; fi
have_msgfmt=0
if command -v msgfmt >/dev/null 2>&1; then have_msgfmt=1; fi

[[ -d "$i18n" ]] || die "çeviri dizini yok: $i18n"

# Temporary .ts lives next to the sources so relative locations stay short.
tmpdir="$(mktemp -d "$root/.i18n.XXXXXX")"
trap 'rm -rf "$tmpdir"' EXIT

sources=()
for d in "$root/common/src" "$root/common/qml" \
         "$root/greeter/src" "$root/greeter/qml" \
         "$root/shell/src" "$root/shell/qml" \
         "$root/retro/src" "$root/retro/qml"; do
  if [[ -d "$d" ]]; then
    sources+=("$d")
  fi
done
if [[ ${#sources[@]} -eq 0 ]]; then
  die "kaynak dizini bulunamadı: $root"
fi

run_lupdate() {
  local tsfile="$1"
  "$lupdate_bin" "${sources[@]}" \
    -extensions cpp,h,qml \
    -source-language tr_TR \
    -locations relative \
    -no-obsolete \
    -silent \
    -ts "$tsfile"
}

ts="$tmpdir/konsolos.ts"
run_lupdate "$ts"
"$lconvert_bin" -i "$ts" -of pot -o "$pot"
printf 'i18n/konsolos.pot güncellendi (%d kaynak dizini)\n' "${#sources[@]}"

for po in "$i18n"/*.po; do
  [[ -e "$po" ]] || continue
  lang="$(basename "$po" .po)"

  if [[ $have_msgmerge -eq 1 ]]; then
    msgmerge --quiet --update --backup=none "$po" "$pot"
  else
    po_ts="$tmpdir/$lang.ts"
    "$lconvert_bin" -i "$po" -of ts -o "$po_ts"
    run_lupdate "$po_ts"
    "$lconvert_bin" -i "$po_ts" -of po -o "$po"
  fi

  stats=""
  if [[ $have_msgfmt -eq 1 ]]; then
    stats="$(msgfmt --statistics -o /dev/null "$po" 2>&1 |
             tr '\n' ' ' |
             sed -e 's/  */ /g' -e 's/^ //' -e 's/ $//')" || true
  fi
  if [[ -n "$stats" ]]; then
    printf '  %s: %s\n' "$lang" "$stats"
  else
    printf '  %s: güncellendi\n' "$lang"
  fi
done
