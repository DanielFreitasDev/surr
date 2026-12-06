#!/usr/bin/env bash
#
# kwin-window.sh — script for nested-kwin.sh: opens the Settings window of a
# build in a theme, over a wallpaper, and saves the nested KWin's screen. It is
# the only shot that shows what the compositor draws around the window: the
# shadow (KWindowShadow) and the sidebar's blur.
#
#   tools/design/nested-kwin.sh [--scale 2] -- tools/design/kwin-window.sh \
#       <out.png> <light|dark> [--binary B] [--page P] \
#       [--wallpaper light|dark|busy] [--switch-theme <out2.png>]
#
# --switch-theme: after the first shot, switches the theme live (to the other
# of the two) the way Plasma's color panel does: writes the scheme to
# kdeglobals and emits KGlobalSettings.notifyChange(PaletteChanged). Takes the
# second shot.
#
# The theme goes in through a kdeglobals with the color scheme in the nested
# KWin's temporary XDG, like in surr-snapshot. The window talks to a D-Bus bus
# of its own, with no service activation: it receives the theme-change notice
# but does not wake KWallet, the portal or the daemon (calls to them fail at
# once). Shadow and blur do not depend on that: they go through Wayland.

set -u -o pipefail

usage() { echo "usage: kwin-window.sh <out.png> <light|dark> [--binary B] [--page P] [--wallpaper light|dark|busy] [--switch-theme out2.png]"; exit 2; }
[ $# -ge 2 ] || usage
OUT="$1"
THEME="$2"
shift 2
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BIN="$ROOT/build-dev/bin/surr"
PAGE=transcription
WALLPAPER="$THEME"
SWITCH=""
while [ $# -gt 0 ]; do
    case "$1" in
        --binary) BIN="$2"; shift 2 ;;
        --page) PAGE="$2"; shift 2 ;;
        --wallpaper) WALLPAPER="$2"; shift 2 ;;
        --switch-theme) SWITCH="$2"; shift 2 ;;
        *) usage ;;
    esac
done
[ -n "${KN_CAPTURE:-}" ] || { echo "run inside nested-kwin.sh"; exit 2; }

color_scheme() {
    local name=BreezeLight
    [ "$1" = dark ] && name=BreezeDark
    cp "/usr/share/color-schemes/$name.colors" "$XDG_CONFIG_HOME/kdeglobals"
    printf '\n[General]\nColorScheme=%s\n' "$name" >> "$XDG_CONFIG_HOME/kdeglobals"
}
color_scheme "$THEME"
export QT_QPA_PLATFORMTHEME=kde

# The window's bus: without <servicedir>, nothing is activated on demand.
cat > "$XDG_RUNTIME_DIR/window-bus.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:path=$XDG_RUNTIME_DIR/window-bus</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
EOF
dbus-daemon --config-file="$XDG_RUNTIME_DIR/window-bus.conf" --nofork > "$XDG_RUNTIME_DIR/bus.log" 2>&1 &
BUS_PID=$!
for _ in $(seq 1 50); do
    [ -S "$XDG_RUNTIME_DIR/window-bus" ] && break
    sleep 0.1
done
BUS="unix:path=$XDG_RUNTIME_DIR/window-bus"

/usr/lib/qt6/bin/qmltestrunner -input "$ROOT/tools/design/wallpaper.qml" "Wallpaper::test_$WALLPAPER" \
    > "$XDG_RUNTIME_DIR/wallpaper.log" 2>&1 &
WALLPAPER_PID=$!
sleep 1.5

DBUS_SESSION_BUS_ADDRESS="$BUS" "$BIN" --settings --page "$PAGE" > "$XDG_RUNTIME_DIR/window.log" 2>&1 &
WINDOW_PID=$!
sleep 4

mkdir -p "$(dirname "$OUT")"
$KN_CAPTURE "$OUT"
rc=$?

if [ $rc -eq 0 ] && [ -n "$SWITCH" ]; then
    OTHER=dark
    [ "$THEME" = dark ] && OTHER=light
    color_scheme "$OTHER"
    DBUS_SESSION_BUS_ADDRESS="$BUS" dbus-send --session --type=signal /KGlobalSettings \
        org.kde.KGlobalSettings.notifyChange int32:0 int32:0
    sleep 2.5
    mkdir -p "$(dirname "$SWITCH")"
    $KN_CAPTURE "$SWITCH"
    rc=$?
fi

kill "$WINDOW_PID" "$WALLPAPER_PID" "$BUS_PID" 2>/dev/null
wait "$WINDOW_PID" "$WALLPAPER_PID" "$BUS_PID" 2>/dev/null
[ $rc -eq 0 ] || cat "$XDG_RUNTIME_DIR/window.log"
exit $rc
