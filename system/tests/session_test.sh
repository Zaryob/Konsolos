#!/bin/sh
# konsolos-session with a stand-in shell: session_test.sh <konsolos-session>
set -eu
session=$1
box=$(mktemp -d)
trap 'rm -rf "${box:?}"' EXIT
mkdir "$box/bin" "$box/home"
cat > "$box/bin/systemctl" <<'S'
#!/bin/sh
echo "$*" >> "$BOX/systemctl"
S
cat > "$box/bin/konsolos-shell" <<'S'
#!/bin/sh
echo "$$" > "$BOX/pid"
case $HOW in
    input) read -r line; echo "$line" > "$BOX/input" ;;
    code) exit 7 ;;
    crash) kill -SEGV $$ ;;
    wait) trap 'sleep 0.3; echo closed > "$BOX/closed"; exit 0' TERM; while :; do sleep 0.1; done ;;
esac
S
chmod +x "$box/bin/systemctl" "$box/bin/konsolos-shell"
export BOX="$box" HOME="$box/home" PATH="$box/bin:$PATH"

fail() { echo "session_test: $*" >&2; exit 1; }
stopped() {
    [ "$(cat "$box/systemctl" 2>/dev/null)" = "--user --no-block stop mpd.service mpd.socket konsolos-assistant.service" ] \
        || fail "$1: services were not stopped once"
    rm -f "$box/systemctl"
}

echo typed | HOW=input sh "$session" || fail "a clean end is not 0"
[ "$(cat "$box/input")" = typed ] || fail "the shell lost its input"
stopped input

code=0; HOW=code sh "$session" || code=$?
[ "$code" = 7 ] || fail "exit code $code instead of 7"
stopped code

code=0; HOW=crash sh "$session" 2>/dev/null || code=$?
[ "$code" -gt 128 ] || fail "a crash gave $code"
stopped crash

# greetd ends the session: the shell gets the time to close, then the services stop.
rm -f "$box/pid"
HOW=wait sh "$session" & pid=$!
while [ ! -s "$box/pid" ]; do sleep 0.05; done
sleep 0.2
[ ! -e "$box/systemctl" ] || fail "services stopped while the shell runs"
kill -TERM "$pid"
wait "$pid" || true
[ -e "$box/closed" ] || fail "the shell was not waited for"
stopped term
echo ok
