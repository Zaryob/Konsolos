# shellcheck shell=bash
# Message translation for the Konsolos shell scripts.
#
# The scripts carry English text: t "Installed: %s" "$name". Translations come
# from i18n/cli/<lang>.po, read directly, so neither gettext nor a generated
# system locale is needed. Works with bash 3.2 (kons also runs on macOS).
#
# The language is taken from KONSOLOS_LANG, then LC_ALL, LC_MESSAGES and LANG.
# Without a catalogue for it the English text is used.

_i18n_ids=()
_i18n_strs=()

_i18n_find() {   # <lang>: path of its catalogue
  local here dir
  here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
  for dir in "${KONSOLOS_I18N_DIR:-}" "$here/../../../i18n/cli" /usr/share/konsolos/i18n/cli; do
    if [[ -n $dir && -r $dir/$1.po ]]; then
      printf '%s' "$dir/$1.po"
      return 0
    fi
  done
  return 1
}

_i18n_load() {
  local lang po id str
  lang="${KONSOLOS_LANG:-${LC_ALL:-${LC_MESSAGES:-${LANG:-}}}}"
  lang="${lang%%.*}"
  lang="${lang%%@*}"
  case "$lang" in ""|C|POSIX|en|en_*) return 0 ;; esac
  # Only names like "tr" or "pt_BR" become part of a path.
  [[ $lang =~ ^[A-Za-z]+(_[A-Za-z]+)?$ ]] || return 0
  po="$(_i18n_find "$lang")" || po="$(_i18n_find "${lang%%_*}")" || return 0
  while IFS= read -r id && IFS= read -r str; do
    printf -v id '%b' "$id"
    printf -v str '%b' "$str"
    _i18n_ids+=("$id")
    _i18n_strs+=("$str")
  done < <(awk '
    # printf %b below expands \n and \\ but not \", so quotes are unescaped here.
    function text(s) { sub(/^[^"]*"/, "", s); sub(/"[ \t]*$/, "", s); gsub(/\\"/, "\"", s); return s }
    function flush() { if (id != "" && str != "" && !fuzzy) { print id; print str }
                       id = ""; str = ""; in_str = 0; fuzzy = next_fuzzy; next_fuzzy = 0 }
    /^#,.*fuzzy/      { next_fuzzy = 1; next }
    /^#/ || /^[ \t]*$/ { next }
    /^msgid /         { flush(); id = text($0); next }
    /^msgstr /        { str = text($0); in_str = 1; next }
    /^"/              { if (in_str) str = str text($0); else id = id text($0) }
    END               { flush() }' "$po")
}

# t FORMAT [ARG...]: prints the translated format, filled in like printf.
# No newline is added. A literal per cent sign is written %%.
t() {
  local fmt="$1" i
  shift
  for ((i = 0; i < ${#_i18n_ids[@]}; i++)); do
    if [[ ${_i18n_ids[i]} == "$fmt" ]]; then
      fmt="${_i18n_strs[i]}"
      break
    fi
  done
  # shellcheck disable=SC2059
  printf -- "$fmt" "$@"
}

_i18n_load
