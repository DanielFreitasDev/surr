#!/usr/bin/env bash
#
# readme.sh — generates the README images (docs/assets) from a build, at
# scale 2 and with both themes, inside the nested KWin (nothing shows on
# screen, nothing of the session is read or written):
#
#   tools/design/readme.sh <folder> [--binary build-dev/bin/surr-snapshot] [--language en_US|pt_BR|es]
#
# The interface language defaults to en_US (README.md); README.pt-BR.md uses
# the pt_BR images (*.pt-BR.png).
#
# Writes to the <folder>:
# - capsule-states.png: the Classic recording, transcribing and done, in the
#   dark and the light theme (tools/design/tst_readme.qml);
# - capsules.png: the ten styles, dark on the left and light on the right;
# - settings.png, capsule-page.png and history.png: the Settings window
#   (surr-snapshot --samples, made-up data) with KWin's shadow and blur, over
#   the stage, on a card with rounded corners;
# - windows/: the three pages in both themes (the ones the README does not use
#   stay for comparison) and raw/: the whole photos.
#
# Look at the images before copying them to docs/assets/. Why it is like this
# (PLAN F6.2): the text comes out in shades of gray, because KWin's virtual
# output reports no subpixel (the README is seen on any screen); the capsule
# comes out with a transparent background, taken from two photos (over black
# and over white), and sits on both light and dark GitHub; the window brings its
# own stage, because the sidebar is translucent and, without a background, would
# show the GitHub page.

set -u -o pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SCALE=2
# The nested KWin's logical screen and the window (surr-snapshot's default
# size): KWin puts the new window in the center.
SCREEN_W=1400
SCREEN_H=900
WINDOW_W=980
WINDOW_H=700
# Card margin around the window, in logical pixels: the "window" step's
# shadow (Brand.js) reaches 56 px, and 10 px further down.
MARGIN_SIDE=56
MARGIN_TOP=48
MARGIN_BOTTOM=68
# README file, surr-snapshot page and theme of each window image: the themes
# alternate, so both show up and the neighbor contrasts.
WINDOWS=(
    "settings models dark"
    "capsule-page capsule light"
    "history history dark"
)

# ---- Script inside the nested KWin: stage, window, photo --------------------
if [ "${1:-}" = "--inside" ]; then
    PHOTO="$2" BIN="$3" PAGE="$4" THEME="$5"
    SNAP="$XDG_RUNTIME_DIR/snapshot"
    mkdir -p "$SNAP"
    "$BUILD_BIN/surr-qmltest" -input "$ROOT/tools/design/wallpaper.qml" \
        "Wallpaper::test_stage_$THEME" > "$XDG_RUNTIME_DIR/wallpaper.log" 2>&1 &
    WALLPAPER=$!
    sleep 1.5
    # --hold: the window stays on screen after its own photo, so KWin can
    # photograph the screen with the shadow and the blur.
    "$BIN" "$SNAP" --theme "$THEME" --pages "$PAGE" --samples --no-notice --shortcut Pause \
        --language "$README_LANGUAGE" \
        --hold 10000 > "$XDG_RUNTIME_DIR/snapshot.log" 2>&1 &
    WINDOW=$!
    for _ in $(seq 1 300); do
        compgen -G "$SNAP/*.png" > /dev/null && break
        sleep 0.1
    done
    rc=1
    if compgen -G "$SNAP/*.png" > /dev/null; then
        # The window's own photo is out already; a moment more for the file to
        # close and the frame to reach KWin.
        sleep 0.8
        $KN_CAPTURE "$PHOTO" && rc=0
        cp "$(compgen -G "$SNAP/*.png" | head -1)" "${PHOTO%.png}-window.png"
    else
        echo "the window did not photograph itself:"
        cat "$XDG_RUNTIME_DIR/snapshot.log"
    fi
    kill "$WINDOW" "$WALLPAPER" 2>/dev/null
    wait "$WINDOW" "$WALLPAPER" 2>/dev/null
    exit $rc
fi

if [ "${1:-}" = "--inside-capsule" ]; then
    # The capsule texts follow LANGUAGE (KI18n), as in the test suite.
    cd "$2" && LANGUAGE="$README_LANGUAGE" "$BUILD_BIN/surr-qmltest" -input "$ROOT/tools/design/tst_readme.qml"
    exit $?
fi

# ---- Outside: builds the images ---------------------------------------------
usage() { echo "usage: readme.sh <folder> [--binary build-dev/bin/surr-snapshot] [--language en_US|pt_BR|es]"; exit 2; }
[ $# -ge 1 ] || usage
OUT="$1"
shift
BIN="$ROOT/build-dev/bin/surr-snapshot"
README_LANGUAGE=en_US
while [ $# -gt 0 ]; do
    case "$1" in
        --binary) BIN="$2"; shift 2 ;;
        --language) README_LANGUAGE="$2"; shift 2 ;;
        *) usage ;;
    esac
done
[ -x "$BIN" ] || { echo "no surr-snapshot at $BIN (build build-dev)"; exit 2; }
BIN="$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")"
# The project's QML test runner sits next to the snapshot tool; the nested
# script reads it from here.
export BUILD_BIN="$(dirname "$BIN")"
export README_LANGUAGE
mkdir -p "$OUT/raw" "$OUT/windows"
OUT="$(cd "$OUT" && pwd)"
PY="python3 -I $ROOT/tools/design/readme.py"
failures=0

echo "== capsule"
if timeout 300 "$ROOT/tools/design/nested-kwin.sh" --scale "$SCALE" --size "${SCREEN_W}x1500" -- \
    "$0" --inside-capsule "$OUT/raw" > "$OUT/raw/capsule.log" 2>&1; then
    $PY background "$OUT/raw/capsule-states-on-black.png" "$OUT/raw/capsule-states-on-white.png" \
        "$OUT/capsule-states.png" || failures=$((failures + 1))
    $PY background "$OUT/raw/capsules-on-black.png" "$OUT/raw/capsules-on-white.png" \
        "$OUT/capsules.png" || failures=$((failures + 1))
else
    echo "the capsule scene failed:"
    tail -20 "$OUT/raw/capsule.log"
    failures=$((failures + 1))
fi

# Where the window lands in the photo (photo pixels) and the card's crop.
JX=$(( (SCREEN_W - WINDOW_W) / 2 * SCALE ))
JY=$(( (SCREEN_H - WINDOW_H) / 2 * SCALE ))
CX=$(( JX - MARGIN_SIDE * SCALE ))
CY=$(( JY - MARGIN_TOP * SCALE ))
CW=$(( (WINDOW_W + 2 * MARGIN_SIDE) * SCALE ))
CH=$(( (WINDOW_H + MARGIN_TOP + MARGIN_BOTTOM) * SCALE ))

for page in models capsule history; do
    for theme in dark light; do
        echo "== window: $page, theme $theme"
        photo="$OUT/raw/$page-$theme.png"
        if timeout 120 "$ROOT/tools/design/nested-kwin.sh" --scale "$SCALE" --size "${SCREEN_W}x${SCREEN_H}" -- \
            "$0" --inside "$photo" "$BIN" "$page" "$theme" > "${photo%.png}.log" 2>&1 \
            && $PY check "$photo" "${photo%.png}-window.png" "$JX" "$JY" \
            && $PY card "$photo" "$OUT/windows/$page-$theme.png" "$CX" "$CY" "$CW" "$CH" "$theme" "$SCALE"; then
            :
        else
            echo "failed: $page, theme $theme (log in ${photo%.png}.log)"
            failures=$((failures + 1))
        fi
    done
done

for line in "${WINDOWS[@]}"; do
    read -r name page theme <<< "$line"
    cp "$OUT/windows/$page-$theme.png" "$OUT/$name.png" 2>/dev/null || failures=$((failures + 1))
done

echo
if [ "$failures" -gt 0 ]; then
    echo "FAILED: $failures part(s)"
    exit 1
fi
echo "images in $OUT (look at them before copying to docs/assets/)"
