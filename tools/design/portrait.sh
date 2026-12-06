#!/usr/bin/env bash
#
# portrait.sh — photographs the visual-refinement matrix (docs/design/REQUEST.md §4):
# the Settings window, the capsule through the daemon and through the lab, and
# the components, in software and on the GPU, at the requested scales.
#
#   tools/design/portrait.sh <folder> [parts…]
#
# Parts (with none, all): window, window-robustness, capsule, lab,
# components, icons. Each one runs isolated (temporary XDG, no D-Bus: which is
# what surr-snapshot already does) and with a deadline; what fails goes into the
# report <folder>/portrait.log and the rest carries on.
#
# Variables: BIN (default build-dev/bin), SOURCE (where the labs and the icon
# read the QML and the SVG from; default the repository root: to freeze a
# portrait, point BIN at a copy of the binaries and SOURCE at a
# `git archive` of the same commit), SCALES (default "1 2"),
# CAPSULE_THEMES (default "light dark": they only matter once the capsule knows
# the theme; before that the two come out the same).
#
# On the GPU means: Xvfb with software OpenGL (llvmpipe), the same RHI path as
# the session; "sw" is Qt Quick's software renderer, the one in verify.sh and in
# the package test (gotcha-snapshot-without-gpu.md). The labs run on the
# project's own runner, BIN/surr-qmltest (Qt's stock qmltestrunner cannot load
# the app's QML).

set -u -o pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:?usage: portrait.sh <folder> [parts…]}"
shift
PARTS=("$@")
[ ${#PARTS[@]} -eq 0 ] && PARTS=(window window-robustness capsule lab components icons)
BIN="${BIN:-$ROOT/build-dev/bin}"
SOURCE="${SOURCE:-$ROOT}"
SCALES="${SCALES:-1 2}"
CAPSULE_THEMES="${CAPSULE_THEMES:-light dark}"
QMLTEST="$BIN/surr-qmltest"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
LOG="$OUT/portrait.log"
: > "$LOG"
failures=0

wants() {
    local p
    for p in "${PARTS[@]}"; do [ "$p" = "$1" ] && return 0; done
    return 1
}

# Runs a command with a deadline, in software or on the GPU (Xvfb + xcb).
run() {
    local render="$1" deadline="$2"
    shift 2
    if [ "$render" = gpu ]; then
        timeout "$deadline" xvfb-run -a -s "-screen 0 3840x2400x24" \
            env QT_QPA_PLATFORM=xcb "$@"
    else
        timeout "$deadline" env QT_QPA_PLATFORM=offscreen "$@"
    fi
}

record() {
    local rc="$1" name="$2" output="$3"
    if [ "$rc" -eq 0 ]; then
        echo "ok    $name" >> "$LOG"
    else
        echo "FAIL  $name (rc $rc): $output" >> "$LOG"
        failures=$((failures + 1))
    fi
}

# ---- Window: 11 pages × theme × size × renderer × scale --------------------
window() {
    local render scale theme size dir
    for render in sw gpu; do
        for scale in $SCALES; do
            for theme in light dark; do
                for size in 760x520 980x700 1440x960; do
                    dir="$OUT/window/$render-x$scale"
                    mkdir -p "$dir"
                    QT_SCALE_FACTOR="$scale" run "$render" 240 "$BIN/surr-snapshot" "$dir" \
                        --theme "$theme" --size "$size" --samples --no-notice --shortcut Pause \
                        > "$dir/$theme-$size.log" 2>&1
                    record $? "window $render x$scale $theme $size" "$dir/$theme-$size.log"
                done
            done
        done
    done
}

# ---- Window at fractional scales (robustness) --------------------------------
window_robustness() {
    local scale theme dir
    for scale in 1.25 1.5; do
        for theme in light dark; do
            dir="$OUT/window/sw-x$scale"
            mkdir -p "$dir"
            QT_SCALE_FACTOR="$scale" run sw 240 "$BIN/surr-snapshot" "$dir" \
                --theme "$theme" --size 980x700 --samples --no-notice --shortcut Pause \
                > "$dir/$theme.log" 2>&1
            record $? "window sw x$scale $theme" "$dir/$theme.log"
        done
    done
}

# ---- Capsule the way the daemon creates it (OverlayController), transparent PNG
capsule() {
    local render scale theme dir
    for render in sw gpu; do
        for scale in $SCALES 1.25 1.5; do
            # Fractional ones only in software: robustness, not the whole matrix.
            if [ "$render" = gpu ] && [ "$scale" != 1 ] && [ "$scale" != 2 ]; then
                continue
            fi
            for theme in $CAPSULE_THEMES; do
                dir="$OUT/capsule/$render-x$scale/$theme"
                mkdir -p "$dir"
                QT_SCALE_FACTOR="$scale" run "$render" 300 "$BIN/surr-snapshot" "$dir" \
                    --capsule --theme "$theme" --capsule-theme "$theme" > "$dir/capsule.log" 2>&1
                record $? "capsule $render x$scale $theme" "$dir/capsule.log"
            done
        done
    done
}

# ---- Lab: phases × backdrop (× theme), sizes, position -------------------------
lab() {
    local render scale dir
    for render in sw gpu; do
        for scale in $SCALES; do
            dir="$OUT/lab/$render-x$scale"
            mkdir -p "$dir"
            (cd "$dir" && QT_SCALE_FACTOR="$scale" run "$render" 900 "$QMLTEST" \
                -input "$SOURCE/tools/capsules/tst_lab.qml") > "$dir/lab.log" 2>&1
            record $? "lab $render x$scale" "$dir/lab.log"
        done
    done
}

# ---- Components: the states of each control, in both themes ------------------
components() {
    local render scale dir
    [ -f "$SOURCE/tools/design/tst_components_lab.qml" ] || { echo "skipped components (no lab)" >> "$LOG"; return; }
    for render in sw gpu; do
        for scale in $SCALES; do
            dir="$OUT/components/$render-x$scale"
            mkdir -p "$dir"
            (cd "$dir" && QT_SCALE_FACTOR="$scale" run "$render" 600 "$QMLTEST" \
                -input "$SOURCE/tools/design/tst_components_lab.qml") > "$dir/components.log" 2>&1
            record $? "components $render x$scale" "$dir/components.log"
        done
    done
}

# ---- Icons: the app's at the sizes Plasma asks for it ------------------------
icons() {
    local dir="$OUT/icons" t e
    mkdir -p "$dir"
    for t in 16 22 24 32 48 64 128 256; do
        magick -background none -density 384 "$SOURCE/data/icons/br.com.cepify.Surr.svg" \
            -resize "${t}x${t}" "$dir/app-$t.png" 2>> "$LOG"
        record $? "icon $t" "$LOG"
    done
    # The way Plasma shows them: through the KDE platform theme, with the file
    # of each size, over the theme's color, with the tray icons beside it.
    for e in 1 2; do
        "$ROOT/tools/design/icons.sh" "$dir/plasma-x$e" --fonte "$SOURCE" --escala "$e" >> "$LOG" 2>&1
        record $? "icons in Plasma x$e" "$LOG"
    done
}

wants window && window
wants window-robustness && window_robustness
wants capsule && capsule
wants lab && lab
wants components && components
wants icons && icons

echo "failures: $failures" >> "$LOG"
cat "$LOG"
[ "$failures" -eq 0 ]
