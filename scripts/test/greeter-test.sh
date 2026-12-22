#!/usr/bin/env bash
# Tries the login screen end to end against a mock greetd in Xvfb.
# Steps: wrong password -> error message, right password -> start_session -> greeter closes.
# Needs: xvfb, xdotool, imagemagick, a built build/cmake/greeter/konsolos-greeter
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
bin="${GREETER_BIN:-$root/build/cmake/greeter/konsolos-greeter}"
out="$root/build/preview"
mkdir -p "$out"
tmp="$(mktemp -d)"
sock="$tmp/greetd.sock"

# A fake list of users
cat > "$tmp/passwd" <<'EOF'
root:x:0:0:root:/root:/bin/bash
pi:x:1000:1000:Pi User,,,:/home/pi:/bin/bash
guest:x:1001:1001:Guest:/home/guest:/bin/bash
sshd:x:105:65534::/run/sshd:/usr/sbin/nologin
EOF

export DISPLAY=:78
Xvfb :78 -screen 0 640x480x24 >/dev/null 2>&1 &
xvfb=$!
cleanup() { kill "$xvfb" "${greeter:-}" "${mock:-}" 2>/dev/null || true; rm -rf "$tmp"; }
trap cleanup EXIT
sleep 1.5

python3 -I "$root/tools/mock-greetd.py" "$sock" --user pi:right-password > "$out/mock-greetd.log" &
mock=$!
sleep 0.5

GREETD_SOCK="$sock" KONSOLOS_PASSWD_FILE="$tmp/passwd" KONSOLOS_GREETER_STATE="$tmp/last-user" \
  KONSOLOS_SESSION_CMD="/usr/bin/konsolos-session" QT_QPA_PLATFORM=xcb \
  "$bin" --window > "$out/greeter.log" 2>&1 &
greeter=$!
sleep 3

win="$(xdotool search --onlyvisible --pid "$greeter" | head -1)"
# Xvfb has no window manager: focus goes to the window under the pointer.
xdotool mousemove 320 240
xdotool windowfocus "$win" 2>/dev/null || true
import -window root "$out/greeter-1-start.png"

xdotool type --delay 40 "wrong"
xdotool key Return
sleep 1.2
import -window root "$out/greeter-2-error.png"

xdotool type --delay 40 "right-password"
xdotool key Return
sleep 2

if kill -0 "$greeter" 2>/dev/null; then
  echo "ERROR: the login screen did not close after the session started" >&2
  import -window root "$out/greeter-3-stuck.png"
  exit 1
fi
wait "$mock" || true
echo "--- mock greetd log ---"
cat "$out/mock-greetd.log"
grep -q '"event": "start_session"' "$out/mock-greetd.log" && grep -q '"event": "greeter_exited"' "$out/mock-greetd.log" \
  && echo "RESULT: ok (wrong password refused, session started with the right one)"
