#!/bin/sh
# packaging/release-notes.sh <version>: prints the section of that version in CHANGELOG.md.
# Links to files of the repository are made complete, because a release page has no folder.
# Fails if there is no such section or nothing in it.
set -eu
version="${1:?usage: release-notes.sh <version>}"
root="$(cd "$(dirname "$0")/.." && pwd)"
notes="$(awk -v want="## $version" '
  /^## / { inside = ($0 == want); next }
  inside { print }
' "$root/CHANGELOG.md" |
  sed -E "s#\]\((docs/[^)]*)\)#](https://github.com/Zaryob/Konsolos/blob/v$version/\1)#g")"
if [ -z "$(printf '%s' "$notes" | tr -d '[:space:]')" ]; then
  echo "CHANGELOG.md has no section \"## $version\"" >&2
  exit 1
fi
printf '%s\n' "$notes" | sed '/./,$!d'
