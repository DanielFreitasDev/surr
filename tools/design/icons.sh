#!/usr/bin/env bash
#
# icons.sh — sheet of the application icon and the tray icons at the sizes
# Plasma asks for (16, 22, 24, 32 and 48), in both themes, loaded the way
# Plasma loads them: through the KDE platform theme, which picks the file of
# the size (hicolor/<N>x<N>) and paints the ColorScheme-* classes.
#
#   tools/design/icons.sh <folder> [--fonte DIR] [--escala N]
#
# --fonte: the tree data/icons comes from (default: this repository; the
# "before" portrait passes the frozen tree). Writes icons-theme-light.png and
# icons-theme-dark.png to the <folder>. (The option names stay in Portuguese:
# they are the interface of the design scripts.)
#
# Everything in a temporary XDG: XDG_DATA_HOME too, otherwise the icon
# installed on the machine (package or ~/.local) beats the tree's. Nothing of
# the session is read or written.

set -u -o pipefail

usage() { echo "usage: icons.sh <folder> [--fonte DIR] [--escala N]"; exit 2; }
[ $# -ge 1 ] || usage
OUT="$1"
shift
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SOURCE="$ROOT"
SCALE=1
while [ $# -gt 0 ]; do
    case "$1" in
        --fonte) SOURCE="$2"; shift 2 ;;
        --escala) SCALE="$2"; shift 2 ;;
        *) usage ;;
    esac
done
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
TMP="$(mktemp -d "${XDG_RUNTIME_DIR:-/tmp}/icons.XXXXXX")"

# The tree's icons, where the hicolor theme looks for them.
DATA="$TMP/dados"
mkdir -p "$DATA/icons/hicolor/scalable/apps"
cp "$SOURCE/data/icons/br.com.cepify.Surr.svg" "$DATA/icons/hicolor/scalable/apps/"
for d in "$SOURCE"/data/icons/*x*/; do
    [ -d "$d" ] || continue
    n="$(basename "$d")"
    mkdir -p "$DATA/icons/hicolor/$n/apps"
    cp "$d"br.com.cepify.Surr.svg "$DATA/icons/hicolor/$n/apps/"
done

rc=0
for scheme in BreezeLight BreezeDark; do
    cfg="$TMP/cfg-$scheme"
    mkdir -p "$cfg" "$TMP/cache-$scheme"
    cp "/usr/share/color-schemes/$scheme.colors" "$cfg/kdeglobals"
    printf '\n[General]\nColorScheme=%s\n' "$scheme" >> "$cfg/kdeglobals"
    (cd "$OUT" && timeout 120 xvfb-run -a -s "-screen 0 1920x1200x24" env \
        QT_QPA_PLATFORM=xcb QT_QPA_PLATFORMTHEME=kde QT_SCALE_FACTOR="$SCALE" \
        XDG_CONFIG_HOME="$cfg" XDG_CACHE_HOME="$TMP/cache-$scheme" \
        XDG_DATA_HOME="$DATA" XDG_DATA_DIRS="$DATA:/usr/local/share:/usr/share" \
        /usr/lib/qt6/bin/qmltestrunner -input "$ROOT/tools/design/tst_icons.qml") \
        > "$TMP/$scheme.log" 2>&1 || { rc=1; cat "$TMP/$scheme.log"; }
done
exit $rc
