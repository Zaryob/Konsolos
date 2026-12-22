#!/usr/bin/env bash
# Refreshes i18n/konsolos.pot from the sources and merges it into every i18n/*.po.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
i18n="$root/i18n"
pot="$i18n/konsolos.pot"

die() { printf 'i18n-guncelle: %s\n' "$*" >&2; exit 1; }

# Ensures the Qt header fields exist in a .po header. Idempotent.
ensure_header() {
  local po="$1" lang="$2" tmp
  tmp="$(mktemp "${po}.XXXXXX")"
  if LANG_CODE="$lang" awk '
    { lines[++n] = $0 }
    END {
      qt_line = "\"X-Qt-Contexts: true\\n\""
      lang_line = "\"X-Language: " ENVIRON["LANG_CODE"] "\\n\""

      msgid_at = 0
      for (i = 1; i <= n; i++) {
        if (lines[i] == "msgid \"\"") { msgid_at = i; break }
      }

      msgstr_at = 0
      if (msgid_at > 0) {
        for (i = msgid_at + 1; i <= n; i++) {
          if (lines[i] == "") break
          if (lines[i] == "msgstr \"\"") { msgstr_at = i; break }
        }
      }

      if (msgstr_at == 0) {
        for (i = 1; i <= n; i++) print lines[i]
      } else {
        end_at = n + 1
        for (i = msgstr_at + 1; i <= n; i++) {
          if (lines[i] == "") { end_at = i; break }
        }

        has_qt = 0
        has_lang = 0
        for (i = msgid_at; i < end_at; i++) {
          if (index(lines[i], "X-Qt-Contexts") > 0) has_qt = 1
          if (index(lines[i], "X-Language") > 0) has_lang = 1
        }

        for (i = 1; i <= msgstr_at; i++) print lines[i]
        if (!has_qt) print qt_line
        if (!has_lang) print lang_line
        for (i = msgstr_at + 1; i <= n; i++) print lines[i]
      }
    }
  ' "$po" > "$tmp"; then
    cat "$tmp" > "$po"
  else
    rm -f "$tmp"
    die "başlık düzenlenemedi: $po"
  fi
  rm -f "$tmp"
}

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
         "$root/retro/src" "$root/retro/qml" \
         "$root/term/src" "$root/term/qml" \
         "$root/sysmon/src" "$root/sysmon/qml" \
         "$root/ssh/src" "$root/ssh/qml" \
         "$root/network/src" "$root/network/qml" \
         "$root/files/src" "$root/files/qml" \
         "$root/assistant/src" "$root/assistant/qml" \
         "$root/media/src" "$root/media/qml" \
         "$root/pins/src" "$root/pins/qml" \
         "$root/apps/src" "$root/apps/qml" \
         "$root/ui/src" "$root/ui/qml"; do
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

  ensure_header "$po" "$lang"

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
