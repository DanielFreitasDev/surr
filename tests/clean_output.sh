#!/usr/bin/env bash
# The daemon exits cleanly through quitForUpdate, the path of every update (0.9).
#
# Until the 0.9 manual check (2026-12-03), the controller was destroyed after Qt
# tore the application down: the history did not close the database
# ("QSqlDatabase requires a QCoreApplication") and the capsule warned
# "disconnect: Unexpected nullptr" on every update. Isolated instance
# (--instance: no portal, no tray, keys in a file), temporary XDG and its own
# session bus, without service activation: nothing of the user's is touched and
# nothing shows on screen.
#
# Usage: clean_output.sh <surr binary> <bus configuration>
set -u

if [ "${1:-}" = "--inside" ]; then
    # Already inside the isolated bus.
    bin=$2 d=$3
    mkdir -p "$d/config" "$d/data" "$d/cache" "$d/run"
    chmod 700 "$d/run"
    export XDG_CONFIG_HOME="$d/config" XDG_DATA_HOME="$d/data" XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/run"
    QT_QPA_PLATFORM=offscreen "$bin" --instance clean_output --no-portal > "$d/surr.log" 2>&1 &
    pid=$!
    for _ in $(seq 1 200); do
        grep -q " ready" "$d/surr.log" && break
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
    if ! grep -q " ready" "$d/surr.log"; then
        echo "FAILED: the instance was not ready within 20 s"
        cat "$d/surr.log"
        kill -9 "$pid" 2>/dev/null
        exit 1
    fi
    if ! gdbus call --session --dest br.com.cepify.Surr.Instance_clean_output --object-path /Control \
        --method br.com.cepify.Surr.Control.quitForUpdate >/dev/null; then
        echo "FAILED: quitForUpdate did not reach the instance"
        kill -9 "$pid" 2>/dev/null
        exit 1
    fi
    for _ in $(seq 1 200); do
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
    if kill -0 "$pid" 2>/dev/null; then
        echo "FAILED: the instance did not exit within 20 s"
        kill -9 "$pid" 2>/dev/null
        exit 1
    fi
    wait "$pid"
    rc=$?
    failed=0
    if [ "$rc" -ne 0 ]; then
        echo "FAILED: the instance exited with $rc"
        failed=1
    fi
    if grep -E "QSqlDatabase requires a QCoreApplication|Unexpected nullptr parameter" "$d/surr.log"; then
        echo "FAILED: teardown warning on exit (the controller was destroyed after the application)"
        failed=1
    fi
    [ "$failed" -eq 0 ] && echo "clean output: rc 0, no teardown warning"
    exit "$failed"
fi

bin=${1:?usage: clean_output.sh <surr binary> <bus configuration>}
conf=${2:?missing the bus configuration}
for tool in dbus-run-session gdbus; do
    command -v "$tool" >/dev/null || { echo "no $tool: test skipped"; exit 77; }
done
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
dbus-run-session --config-file="$conf" -- bash "$0" --inside "$bin" "$d"
