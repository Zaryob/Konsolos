#!/usr/bin/env bash
# Test of konsolos-package with stand-ins for apt-get, systemctl and systemd-run: needs no
# root and touches no package.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
helper="$root/system/lib/konsolos/konsolos-package"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/bin"

fail() { echo "package-test: $*" >&2; exit 1; }

cat > "$tmp/bin/systemctl" <<'E'
#!/bin/sh
exit 3
E
cat > "$tmp/bin/systemd-run" <<'E'
#!/bin/sh
while [ "${1#--}" != "$1" ]; do shift; done
"$@" || true
E
cat > "$tmp/bin/apt-get" <<E
#!/bin/sh
echo "\$*" >> "$tmp/calls"
if [ "\$1" = -s ]; then
  echo "Remv \$3 [1.0]"
  [ "\$3" = library ] && echo "Remv app [2.0]"
  exit 0
fi
case "\$*" in *broken*) echo "E: Unable to locate package broken"; exit 100 ;; esac
exit 0
E
chmod +x "$tmp/bin/"*
printf 'greetd\n' > "$tmp/protected"
export PATH="$tmp/bin:$PATH" KONSOLOS_PACKAGE_STATE="$tmp/state" KONSOLOS_PROTECTED_PACKAGES="$tmp/protected"

# expect <state> <arguments...>
expect() {
  local want="$1"; shift
  : > "$tmp/calls"
  "$helper" start "$@"
  [[ "$(cat "$tmp/state/state")" == "$want" ]] || fail "$*: $(cat "$tmp/state/state"), expected: $want"
}

expect "done check" check
grep -q ' update$' "$tmp/calls" || fail "check did not refresh the lists"
expect "done upgrade" upgrade
grep -q -- '--with-new-pkgs upgrade$' "$tmp/calls" || fail "upgrade must not remove packages"
expect "done install app" install app
grep -q -- '--no-remove install app$' "$tmp/calls" || fail "install must not remove packages"
expect "failed install broken" install broken
grep -q 'Unable to locate' "$tmp/state/log" || fail "the error is not in the log"
expect "done remove app" remove app
grep -q ' remove app$' "$tmp/calls" || fail "app was not removed"

# A package others need, and one Konsolos needs: nothing is removed.
expect "failed remove library" remove library
grep -v '^-s' "$tmp/calls" && fail "library was removed although app needs it"
expect "failed remove greetd" remove greetd
[[ ! -s "$tmp/calls" ]] || fail "greetd was removed"

for bad in "install app-" "install -y" "install" "remove a;b" "check app" "purge app"; do
  # shellcheck disable=SC2086
  if "$helper" start $bad 2>/dev/null; then fail "accepted: $bad"; fi
done
echo "package-test: ok"
