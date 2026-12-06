import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * Spectrum: a wide spectrum analyzer, like the one in a studio equalizer. An
 * almost black pill, 56 thin bars mirrored around the middle line (the bottom
 * half is a reflection, dimmer) and the colors running through a rainbow that
 * starts at the capsule color and rotates the hue by 0.7 of a turn. On top of
 * each bar, a "peak" that holds for an instant and falls with gravity, like in
 * real analyzers.
 *
 * There is only one level number (the microphone does not send bands): the
 * "spectrum" is synthesized. Each bar has its own smooth noise (sums of sines
 * with different frequencies per bar), a voice spectral tilt (bass and the
 * first formant higher, treble falling) and all of it times the smoothed level.
 * It reads as a voice, not as random noise.
 *
 * Phases: preparing, the bars undulate close to the line; working, low bars in
 * the state color and a glow that sweeps from one side to the other; done,
 * error and notice, the bars retract into a thin line in the state color and
 * the text appears with the state seal.
 *
 * Dark: the usual almost black pill, where the rainbow shines. Light: opaque
 * white pill, and each hue of the rainbow goes through the light capsule rule
 * (CapsuleTokens.adapt: same hue, lightness down to 3.2:1 on the white);
 * without that, yellow and green would vanish on the white. The reflection
 * stays lighter than the bars, the peak becomes a darker cap (in the light
 * theme, light is ink) and the background lights become a light tint.
 *
 * Pixel grid: every measurement goes through px(); the bars have integer width,
 * integer x and, when still (thumbnail), integer height and position, with the
 * horizon line on a pixel row. Live, the heights are continuous: they change
 * every frame, and pixel steps would make the spectrum jitter.
 *
 * Everything is Rectangle without gradient, plus shapes (QtQuick.Shapes): the
 * software renderer draws it the same, without MultiEffect. A single
 * FrameAnimation only recalculates the heights and the peaks.
 */
CapsuleStyle {
    id: s

    designWidth: 480
    designHeight: 60

    readonly property int count: 56

    // ---- Palette ----------------------------------------------------------
    // With the "White" color the hue is -1 (a color without hue): the rainbow
    // starts at red and the minimum saturation guarantees that it exists.
    readonly property real hue: s.accent.hslHue < 0 ? 0 : s.accent.hslHue
    readonly property real sat: Math.max(0.85, s.accent.hslSaturation)
    readonly property real lum: Math.max(0.6, Math.min(0.68, s.accent.hslLightness))
    function rainbow(u) {
        return Qt.hsla((s.hue + 0.7 * u) % 1, s.sat, s.lum, 1)
    }
    /// The rainbow of the 56 bars, already in the theme: in dark, today's; in
    /// light, each hue darkened until it reads on the body. Computed once per
    /// color and theme (adapt is a loop in OKLCH: per bar and per frame it
    /// would be needlessly expensive).
    readonly property var palette: {
        const out = []
        for (let i = 0; i < s.count; ++i) {
            const c = s.rainbow(i / (s.count - 1))
            out.push(s.dark ? c : Qt.color(Tokens.adapt(c, false)))
        }
        return out
    }
    /// The rainbow color at position u (0 to 1) of the strip.
    function hueAt(u) {
        return s.palette[Math.round(Math.max(0, Math.min(1, u)) * (s.count - 1))]
    }
    /// The sweeping glow: light in the dark theme; in the light theme, a more
    /// vivid tone of the state that still reads on the white.
    readonly property color sweepColor: s.dark ? Qt.lighter(s.tone, 1.7) : Qt.color(Tokens.adapt(Qt.lighter(s.tone, 1.45), false))
    /// The seal mark: dark on the light tones of the dark theme (and on the
    /// notice amber in the light theme), white on the deep tones of the light
    /// theme (Tokens.onTone).
    readonly property color markInk: Tokens.onTone(s.dark, s.tone)
    /// A measurement that moves every frame when live; when still, on the grid.
    function snap(v) {
        return s.live ? v : Math.round(v)
    }
    function blend(a, b, k) {
        return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1)
    }
    /// 0 = rainbow, 1 = the state color.
    property real toneMix: s.listening ? 0 : 1
    Behavior on toneMix { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    readonly property bool settled: s.success || s.error || s.notice
    /// Done, error and notice: the bars settle on the line.
    property real calm: s.settled ? 1 : 0
    Behavior on calm { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    /// The sweeping glow, lit only while working.
    property real sweepOn: s.working ? 1 : 0
    Behavior on sweepOn { NumberAnimation { duration: s.motion.morph } }

    function barColor(u) {
        const base = s.blend(s.hueAt(u), s.tone, s.toneMix * 0.88)
        if (s.sweepOn <= 0.001) {
            return base
        }
        const d = (u - s.shownSweep) / 0.09
        return s.blend(base, s.sweepColor, 0.75 * s.sweepOn * Math.exp(-d * d))
    }

    // ---- Synthesized spectrum ---------------------------------------------
    property real t: 0
    /// Smoothed level: rises fast, falls slowly.
    property real lv: 0
    /// Position of the sweeping glow (0 to 1), back and forth.
    property real sweep: 0.5
    property var bands: []
    property var peaks: []
    property var fall: []
    property var hold: []

    /// The target height (0 to 1) of bar i, at instant `time`, with level
    /// `level`.
    function target(i, time, level) {
        const u = i / (s.count - 1)
        // Smooth noise: three sines per bar, with frequencies that change from
        // one bar to the next (neighbors alike, distant ones independent).
        const n = 0.52
                + 0.22 * Math.sin(time * 5.1 + i * 0.57)
                + 0.15 * Math.sin(time * (7.3 + (i % 5) * 0.9) - i * 1.13 + 1.7)
                + 0.11 * Math.sin(time * 12.9 + i * i * 0.071)
        if (s.recording) {
            // Voice tilt: bass and the first formant (~1/5 of the band) higher,
            // treble falling; the first two bars a little lower, like the bass
            // cut of a microphone.
            // The 0.8 power compresses: with the pure tilt (measured on the
            // still frame) the treble stayed at 2 to 3 px and the spectrum
            // looked dead from the middle to the right.
            const f = (u - 0.18) / 0.22
            const tilt = (0.6 + 0.4 * Math.exp(-f * f)) * (1 - 0.32 * u) * (0.7 + 0.3 * Math.min(1, u / 0.05))
            return Math.max(0.03, Math.min(1, Math.pow(level * 1.5 * tilt * n, 0.8)))
        }
        if (s.preparing) {
            return 0.05 + 0.035 * (0.5 + 0.5 * Math.sin(time * 2.4 - i * 0.28))
        }
        if (s.working) {
            const d = (u - (s.live ? s.sweep : 0.35)) / 0.1
            return 0.07 + 0.05 * n + 0.22 * Math.exp(-d * d)
        }
        return 0
    }

    FrameAnimation {
        running: s.animating
        onTriggered: {
            const dt = Math.min(frameTime, 0.05)
            s.t += dt
            const goal = s.recording ? s.level : 0
            s.lv += (goal - s.lv) * (goal > s.lv ? 0.4 : 0.08)
            s.sweep = 0.5 - 0.5 * Math.cos(s.t * 2.1)
            const b = s.bands.length === s.count ? s.bands.slice() : new Array(s.count).fill(0)
            const p = s.peaks.length === s.count ? s.peaks.slice() : new Array(s.count).fill(0)
            const v = s.fall.length === s.count ? s.fall.slice() : new Array(s.count).fill(0)
            const h = s.hold.length === s.count ? s.hold.slice() : new Array(s.count).fill(0)
            for (let i = 0; i < s.count; ++i) {
                const want = s.target(i, s.t, s.lv)
                b[i] += (want - b[i]) * (want > b[i] ? 0.55 : 0.2)
                // Peak: holds for 0.3 s and falls accelerating, like a real
                // one.
                if (b[i] >= p[i]) {
                    p[i] = b[i]
                    v[i] = 0
                    h[i] = 0.3
                } else if (h[i] > 0) {
                    h[i] -= dt
                } else {
                    v[i] += 2.4 * dt
                    p[i] = Math.max(b[i], p[i] - v[i] * dt)
                }
            }
            s.bands = b
            s.peaks = p
            s.fall = v
            s.hold = h
        }
    }

    // Still (gallery thumbnail): a fixed, lively instant of the spectrum, with
    // the peaks at varied heights above the bars (fixed pseudo-random). Live,
    // nothing is computed here: the binding would depend on the clock and would
    // redo the 56 bars every frame for no reason.
    readonly property var stillBands: {
        const out = []
        if (s.live) {
            return out
        }
        for (let i = 0; i < s.count; ++i) {
            out.push(s.target(i, 1.7, s.level))
        }
        return out
    }
    readonly property var stillPeaks: {
        const out = []
        if (s.live) {
            return out
        }
        for (let i = 0; i < s.count; ++i) {
            const r = Math.abs(Math.sin(i * 12.9898) * 43758.5453) % 1
            out.push(s.recording ? Math.min(1, s.stillBands[i] + 0.04 + 0.16 * r) : s.stillBands[i])
        }
        return out
    }
    readonly property var shownBands: s.live && s.bands.length === s.count ? s.bands : s.stillBands
    readonly property var shownPeaks: s.live && s.peaks.length === s.count ? s.peaks : s.stillPeaks
    readonly property real shownLevel: s.live ? s.lv : (s.recording ? s.level : 0)
    readonly property real shownSweep: s.live ? s.sweep : 0.35

    // ---- Body ---------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.92
        transform: Translate {
            id: shake
            y: s.shown ? 0 : 6 * s.unit
            Behavior on y { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Error: a short "no", sideways.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -5 * s.unit; duration: 55 }
            NumberAnimation { target: shake; property: "x"; to: 4 * s.unit; duration: 70 }
            NumberAnimation { target: shake; property: "x"; to: -2 * s.unit; duration: 70 }
            NumberAnimation { target: shake; property: "x"; to: 0; duration: 80 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Halo in the capsule color (or the state color). The gradient reaches
        // zero on the circle of a square, flattened afterwards into the
        // ellipse: in a flattened rectangle it would end before reaching zero
        // and the edge would show as a straight line. It extends 16 px above
        // and below, within the 24 px slack of the window. In the light theme,
        // lighter: light on white becomes a smudge.
        Shape {
            id: halo
            readonly property real d: s.px(200)
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.25 + 0.55 * s.shownLevel + 0.3 * s.calm + 0.2 * s.sweepOn
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: halo.d / 2
                    centerY: halo.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: halo.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.blend(s.hueAt(0.35), s.tone, s.toneMix), s.dark ? 0.34 : 0.2) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.blend(s.hueAt(0.35), s.tone, s.toneMix), s.dark ? 0.12 : 0.06) }
                    GradientStop { position: 1; color: Qt.alpha(s.blend(s.hueAt(0.35), s.tone, s.toneMix), 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                xScale: (body.width + s.px(50)) / halo.d
                yScale: (body.height + s.px(32)) / halo.d
            }
        }

        // Shadow in two layers, a single light, from above, like the Classic
        // and the Island ones: the ambient (wide and soft) and the contact
        // (short and firm), with the values and color from CapsuleTokens.
        // Transparent body: the pill lets a little of what is behind it
        // through, and an opaque body underneath would swap that background for
        // its own color. Before, a strip with a vertical-only gradient and
        // straight sides, which read as a slab under the pill ("fresh eyes"
        // review of 0.7). It only exists with a GPU; in software, the border
        // separates the capsule from the wallpaper.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }

        // Almost black pill in the dark theme: the rainbow needs a dark
        // background to shine. In the light theme, opaque, from the white on
        // top to the light body from the tokens at the bottom: each hue is
        // adapted to 3.2:1 on that body, and with 0.97 opacity and the
        // background at #f4f3fc the accent dropped to 2.85:1 on a dark
        // wallpaper (measured with tools/design/measure.py).
        Shape {
            id: pill
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: pill.height
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(0.075, 0.075, 0.1, 0.95) : "#ffffff" }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(0.03, 0.03, 0.045, 0.96) : Tokens.body(false) }
                }
                PathRectangle { width: pill.width; height: pill.height; radius: pill.height / 2 }
            }
        }

        // Bar back light: three smudges in the colors of the rainbow section
        // below them, stronger with the voice. Each fits in the useful height
        // of the pill (an ellipse that reaches zero at its own outline). In the
        // light theme, a light tint: the bars provide the color.
        Repeater {
            model: 3
            Shape {
                id: backlight
                required property int index
                readonly property real d: s.px(100)
                readonly property real u: 0.17 + 0.33 * index
                x: field.x + field.width * u - d / 2
                y: body.height / 2 - d / 2
                width: d
                height: d
                preferredRendererType: Shape.CurveRenderer
                opacity: (0.15 + 0.6 * s.shownLevel) * (1 - s.toneMix)
                visible: opacity > 0.01
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: backlight.d / 2
                        centerY: backlight.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: backlight.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.hueAt(backlight.u), s.dark ? 0.3 : 0.12) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.hueAt(backlight.u), s.dark ? 0.1 : 0.04) }
                        GradientStop { position: 1; color: Qt.alpha(s.hueAt(backlight.u), 0) }
                    }
                    PathRectangle { width: backlight.d; height: backlight.d }
                }
                transform: Scale {
                    origin.x: backlight.d / 2
                    origin.y: backlight.d / 2
                    xScale: field.width * 0.42 / backlight.d
                    yScale: (body.height - s.px(12)) / backlight.d
                }
            }
        }

        // The glow that sweeps while working (follows the hump of the bars).
        Shape {
            id: sweeper
            readonly property real d: s.px(100)
            x: field.x + field.width * s.shownSweep - d / 2
            y: body.height / 2 - d / 2
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: s.sweepOn
            visible: opacity > 0.01
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: sweeper.d / 2
                    centerY: sweeper.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: sweeper.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.tone, s.dark ? 0.45 : 0.2) }
                    GradientStop { position: 0.45; color: Qt.alpha(s.tone, s.dark ? 0.15 : 0.07) }
                    GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                }
                PathRectangle { width: sweeper.d; height: sweeper.d }
            }
            transform: Scale {
                origin.x: sweeper.d / 2
                origin.y: sweeper.d / 2
                xScale: s.px(120) / sweeper.d
                yScale: (body.height - s.px(14)) / sweeper.d
            }
        }

        // Edge line: while recording, the rainbow itself passing underneath;
        // outside it, the state color. A ring of 1 physical px by the even-odd
        // rule. In the light theme, more opaque: it is what separates the pill
        // from a white wallpaper when there is no shadow.
        Shape {
            id: rim
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: rim.width
                    y2: 0
                    GradientStop { position: 0.1; color: Qt.alpha(s.blend(s.hueAt(0), s.tone, s.toneMix), s.dark ? 0.32 : 0.42) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.blend(s.hueAt(0.45), s.tone, s.toneMix), s.dark ? 0.32 : 0.42) }
                    GradientStop { position: 0.9; color: Qt.alpha(s.blend(s.hueAt(0.9), s.tone, s.toneMix), s.dark ? 0.32 : 0.42) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }
        // Top reflection: the glass catches light. The shape is the whole pill
        // (1 px inward) and what stops at the halfway point is the gradient:
        // the half-height rectangle from before had the corner radius limited
        // to half the shorter side (PathRectangle limits it) and leaked out of
        // the pill curve, in a light wedge at the top ends.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height * 0.5
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.08 : 0.6) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
            }
        }

        // ---- The bars -----------------------------------------------------
        // The width is what the text leaves: with a long message, the spectrum
        // (already retracted into the line) shrinks and the text gets the
        // space.
        Item {
            id: field
            x: s.px(26)
            y: s.px(6)
            height: body.height - s.px(12)
            width: body.width - x - s.px(14) - info.width - s.px(22)
            Behavior on width { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }

            readonly property real mid: height / 2
            /// The horizon: the whole pixel row between the bar and the
            /// reflection (before, half a pixel on each side of a fractional
            /// middle, which left the base of every bar blurred).
            readonly property int horizon: Math.round(mid - 0.5)
            /// Maximum half height of the top bar (the reflection is shorter).
            readonly property real reach: mid - s.px(4)
            readonly property real slot: width / s.count
            /// Integer width: 3 px at scale 1 when it fits (42% of the slot),
            /// never less than 1.
            readonly property int barWidth: Math.max(1, Math.min(s.px(3), Math.round(slot * 0.42)))

            Repeater {
                model: s.count
                Item {
                    id: bar
                    required property int index
                    readonly property real u: index / (s.count - 1)
                    readonly property color hueColor: s.barColor(u)
                    readonly property real level: s.shownBands[index] || 0
                    readonly property real peak: s.shownPeaks[index] || 0
                    readonly property real px: s.snap(Math.max(1, level * field.reach))
                    readonly property real peakTop: s.snap(Math.max(bar.px, bar.peak * field.reach))

                    // Whole pixel: in the software renderer, a 3 px bar at a
                    // fractional position comes out sometimes with 3, sometimes
                    // with 4 px.
                    x: Math.round(index * field.slot + (field.slot - width) / 2)
                    width: field.barWidth
                    height: field.height
                    opacity: 1 - s.calm
                    visible: opacity > 0.01

                    // From the top: the bar, settled on the horizon (the row of
                    // slack between it and the reflection marks the line).
                    Rectangle {
                        width: parent.width
                        radius: width / 2
                        y: field.horizon - bar.px
                        height: bar.px
                        color: bar.hueColor
                    }
                    // From the bottom: the reflection, shorter and lighter than
                    // the bar (in the light theme even more: the translucent
                    // color on the white already lightens).
                    Rectangle {
                        width: parent.width
                        radius: width / 2
                        y: field.horizon + 1
                        height: s.snap(Math.max(1, bar.px * 0.8))
                        color: bar.hueColor
                        opacity: s.dark ? 0.38 : 0.32
                    }
                    // Peaks: only while recording, where they tell the history
                    // of the voice. Dark: light (the lightened color). Light: a
                    // darker cap, which reads on the white.
                    Rectangle {
                        width: parent.width
                        height: s.px(2)
                        radius: height / 2
                        y: field.horizon - bar.peakTop - s.snap(3.5 * s.unit)
                        color: s.dark ? Qt.lighter(bar.hueColor, 1.35) : Qt.darker(bar.hueColor, 1.2)
                        opacity: s.recording && bar.peak > 0.06 ? 0.95 : 0
                        Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                    }
                    Rectangle {
                        width: parent.width
                        height: s.snap(1.5 * s.unit)
                        radius: height / 2
                        y: field.horizon + 1 + s.snap(bar.peakTop * 0.8 + 2.5 * s.unit)
                        color: bar.hueColor
                        opacity: s.recording && bar.peak > 0.06 ? (s.dark ? 0.32 : 0.28) : 0
                        Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                    }
                }
            }

            // The line where the bars settle: thin, in the state color, fading
            // at the ends; and a sheath of light around it.
            Shape {
                id: sheath
                readonly property real d: s.px(60)
                x: parent.width / 2 - d / 2
                y: field.mid - d / 2
                width: d
                height: d
                visible: s.calm > 0.01
                opacity: s.calm
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sheath.d / 2
                        centerY: sheath.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: sheath.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.tone, s.dark ? 0.5 : 0.24) }
                        GradientStop { position: 0.4; color: Qt.alpha(s.tone, s.dark ? 0.18 : 0.08) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: sheath.d; height: sheath.d }
                }
                transform: Scale {
                    origin.x: sheath.d / 2
                    origin.y: sheath.d / 2
                    xScale: field.width / sheath.d
                    yScale: s.px(14) / sheath.d
                }
            }
            Shape {
                id: line
                width: parent.width
                height: s.px(2)
                // On the grid, glued to the horizon of the bars.
                y: Math.round(field.mid - height / 2)
                visible: s.calm > 0.01
                opacity: s.calm
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: line.width
                        y2: 0
                        GradientStop { position: 0; color: Qt.alpha(s.tone, 0) }
                        // Dark: light that lightens in the middle. Light: the
                        // color itself, full in the middle (lightening on the
                        // white would erase it).
                        GradientStop { position: 0.25; color: Qt.alpha(s.dark ? Qt.lighter(s.tone, 1.2) : s.tone, 0.8) }
                        GradientStop { position: 0.5; color: s.dark ? Qt.lighter(s.tone, 1.45) : s.tone }
                        GradientStop { position: 0.75; color: Qt.alpha(s.dark ? Qt.lighter(s.tone, 1.2) : s.tone, 0.8) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: line.width; height: line.height; radius: line.height / 2 }
                }
            }
        }

        // ---- The text, at the right end ---------------------------------------
        Row {
            id: info
            anchors.right: parent.right
            anchors.rightMargin: s.px(22)
            // On the grid: centering by the anchor would give half a pixel with
            // an odd-height body (Small: 51 px).
            y: Math.round((body.height - height) / 2)
            spacing: s.px(8)
            /// What is left for the text after a minimum for the spectrum.
            readonly property real room: body.width - field.x - s.px(14) - s.px(22) - s.px(s.settled ? 60 : 140) - (glyph.visible ? glyph.width + spacing : 0)

            // State seal: a shape, not a Rectangle (the software renderer would
            // make the small circle octagonal).
            Item {
                id: glyph
                anchors.verticalCenter: parent.verticalCenter
                width: s.px(18)
                height: width
                visible: s.settled
                scale: s.settled ? 1 : 0.4
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        // The light from the top left: in the light theme
                        // shorter, so the white mark keeps reading.
                        fillGradient: RadialGradient {
                            centerX: glyph.width / 3
                            centerY: glyph.width * 5 / 18
                            focalX: centerX
                            focalY: centerY
                            centerRadius: glyph.width * 5 / 6
                            GradientStop { position: 0; color: Qt.lighter(s.tone, s.dark ? 1.4 : 1.2) }
                            GradientStop { position: 1; color: s.tone }
                        }
                        PathRectangle { width: glyph.width; height: glyph.height; radius: glyph.width / 2 }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -0.5 * s.unit
                    text: s.success ? "✓" : (s.error ? "!" : "i")
                    color: s.markInk
                    font.pixelSize: s.px(11)
                    font.bold: true
                }
            }

            Text {
                id: caption
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(implicitWidth, info.room))
                text: s.label
                // The time is discreet (small, slightly dimmed): the spectrum
                // is what speaks. A message has reading size.
                color: s.error ? Tokens.inkError(s.dark) : (s.recording ? Tokens.inkSoft(s.dark) : Tokens.ink(s.dark))
                font.pixelSize: s.px(s.recording ? 12 : 13)
                font.weight: Font.DemiBold
                // Equal-width digits: the time does not jitter every tenth.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
