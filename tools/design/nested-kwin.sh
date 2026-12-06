#!/usr/bin/env bash
#
# nested-kwin.sh — runs a script inside a nested KWin, isolated from the
# user's session: its own D-Bus (dbus-run-session), KWin on the virtual
# framebuffer (nothing shows on screen) and its own XDG.
#
#   tools/design/nested-kwin.sh [--escala 2] [--tamanho 1920x1080] -- <script> [args…]
#
# (The option names --escala and --tamanho stay in Portuguese: they are the
# interface of the design scripts.)
#
# Inside the script these hold: WAYLAND_DISPLAY (the nested KWin),
# QT_QPA_PLATFORM=wayland, DBUS_SESSION_BUS_ADDRESS (the nested session's),
# temporary XDG_CONFIG_HOME/XDG_DATA_HOME/XDG_CACHE_HOME and KN_CAPTURE
# (the command that saves the screen: "$KN_CAPTURE out.png [x y w h]").
#
# Why it is like this (docs/learning/gotcha-kwin-blur-behind-window.md):
# - the Wayland socket path has a 108-byte limit, so the XDG_RUNTIME_DIR is
#   short;
# - capturing through ScreenShot2 is only accepted with
#   KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 in the environment of the nested
#   kwin_wayland ITSELF (never in the user's session's). What reads the
#   variable is the plugin qt6/plugins/kwin/plugins/screenshot.so (KWin
#   6.6.7, checked on 2026-12-02); libkwin's KWIN_WAYLAND_NO_PERMISSION_CHECKS
#   does not allow the capture (it refuses "The process is not authorized to
#   take a screenshot").
# - the --scale of kwin_wayland --virtual only multiplies the output size:
#   KWin applies its own output configuration at startup, which gives scale 1
#   to the virtual output (no physical size), and clients got a 2800×1800
#   screen at scale 1 (Screen.devicePixelRatio 1, measured on 2026-12-02).
#   With --escala other than 1, the scale is set from inside, through
#   kscreen-doctor, before the script: the screen keeps the logical --tamanho.

set -u -o pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SCALE=1
SIZE=1920x1080
while [ $# -gt 0 ]; do
    case "$1" in
        --escala) SCALE="$2"; shift 2 ;;
        --tamanho) SIZE="$2"; shift 2 ;;
        --) shift; break ;;
        *) echo "unknown option: $1"; exit 2 ;;
    esac
done
[ $# -ge 1 ] || { echo "usage: nested-kwin.sh [--escala N] [--tamanho WxH] -- <script> [args…]"; exit 2; }

BASE="/run/user/$(id -u)"
[ -d "$BASE" ] || BASE="/tmp"
RT="$(mktemp -d "$BASE/kn.XXXX")"
chmod 700 "$RT"
HOME_DIR="$(mktemp -d)"
cleanup() { rm -rf "$RT" "$HOME_DIR"; }
trap cleanup EXIT

export XDG_RUNTIME_DIR="$RT"
export XDG_CONFIG_HOME="$HOME_DIR/config" XDG_DATA_HOME="$HOME_DIR/data" XDG_CACHE_HOME="$HOME_DIR/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
export KN_CAPTURE="python3 -I $ROOT/tools/design/capture.py"
export KN_SOCKET="kn0"

# shellcheck disable=SC2016
exec timeout 600 dbus-run-session -- bash -c '
    set -u
    KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 kwin_wayland --virtual --socket "$KN_SOCKET" \
        --width "${0%x*}" --height "${0#*x}" --scale "$1" --no-lockscreen \
        > "$XDG_RUNTIME_DIR/kwin.log" 2>&1 &
    KWIN=$!
    for _ in $(seq 1 100); do
        [ -S "$XDG_RUNTIME_DIR/$KN_SOCKET" ] && break
        sleep 0.1
    done
    [ -S "$XDG_RUNTIME_DIR/$KN_SOCKET" ] || { echo "the nested KWin did not open the socket"; cat "$XDG_RUNTIME_DIR/kwin.log"; exit 3; }
    export WAYLAND_DISPLAY="$KN_SOCKET" QT_QPA_PLATFORM=wayland
    if [ "$1" != 1 ]; then
        timeout 20 kscreen-doctor "output.1.scale.$1" > "$XDG_RUNTIME_DIR/kscreen.log" 2>&1
        for _ in $(seq 1 50); do
            timeout 5 kscreen-doctor -o 2>/dev/null | sed "s/\x1b\[[0-9;]*m//g" | grep -qE "Scale: $1( |\$)" && break
            sleep 0.1
        done
        timeout 5 kscreen-doctor -o 2>/dev/null | sed "s/\x1b\[[0-9;]*m//g" | grep -qE "Scale: $1( |\$)" || {
            echo "the nested KWin did not accept scale $1"; cat "$XDG_RUNTIME_DIR/kscreen.log"; exit 3; }
    fi
    shift 1
    "$@"
    rc=$?
    kill "$KWIN" 2>/dev/null
    wait "$KWIN" 2>/dev/null
    exit $rc
' "$SIZE" "$SCALE" "$@"
