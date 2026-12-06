import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * Wave: waves that breathe with your voice, in the spirit of today's voice
 * assistants. Four translucent waves overlap in a pill, each with its own
 * frequency, phase and speed, in colors born from the capsule color (it, a
 * variation of it and its two neighbors on the color wheel). They meet at the
 * ends and grow in the middle, where the voice is.
 *
 * Each wave is a chain of "lenses": the top curve goes, its mirror comes back,
 * and the polygon closes at the crossings with the middle line. With different
 * phases, the lenses of one wave fall between those of the others, and the
 * whole looks like a thread of light that vibrates.
 *
 * Phases: preparing, the waves almost still, breathing; recording, the
 * amplitude follows the smoothed level (rises fast, falls slowly); working,
 * low, calm waves in the state color; done, error and notice, the waves settle
 * into a line in the state color and the text speaks.
 *
 * Dark: the usual midnight-blue pill, with the waves lit from within (the crest
 * lighter, the middle translucent, like glass). Light: opaque white pill, and
 * the waves in deeper tones of the same family: the neighbors go through the
 * light capsule rule (CapsuleTokens.adapt: same hue, lightness down to 3.2:1 on
 * the white), the back variation is the color darkened instead of lightened,
 * and the crest is the color itself, not a lighter one. Lightening on white
 * would make a washed-out pastel; in the light theme, the glow becomes color.
 * Halo and inner light stay lighter: in the light theme, a strong glow is fog.
 *
 * Pixel grid: every measurement goes through px(). The wave curves are
 * continuous (they move every frame, and points on the grid would make the
 * curve jitter); the settled line and the text stay on the grid.
 *
 * Everything is shape and gradient (QtQuick.Shapes): the software renderer
 * draws it the same, without MultiEffect. A FrameAnimation only moves the clock
 * and the level; the points come from bindings that depend on it.
 */
CapsuleStyle {
    id: s

    designWidth: 380
    designHeight: 64

    // ---- Palette ----------------------------------------------------------
    // With the "White" color the hue is -1 (a color without hue): it falls on a
    // neutral blue and the saturation goes to zero, so the neighbors also come
    // out white (in the light theme, White already arrives as graphite, and the
    // neighbors come out graphite too).
    readonly property real hue: s.accent.hslHue < 0 ? 0.62 : s.accent.hslHue
    readonly property real sat: s.accent.hslSaturation < 0.12 ? 0 : Math.max(0.8, s.accent.hslSaturation)
    readonly property real lum: Math.max(0.6, Math.min(0.68, s.accent.hslLightness))
    // Neighbors at ±0.11 of a turn: near 0.07 the four melted into a bluish
    // gray; here the overlap still reads as a single family.
    // The one at index 1 is the back variation: lighter in the dark theme
    // (light), deeper in the light theme (ink); lightening it on the white
    // would erase it.
    readonly property var baseColors: [
        s.accent,
        s.dark ? Qt.lighter(s.accent, 1.3) : Qt.darker(s.accent, 1.3),
        s.onBody(Qt.hsla((s.hue + 0.11) % 1, s.sat, s.lum, 1)),
        s.onBody(Qt.hsla((s.hue + 0.89) % 1, s.sat, s.lum, 1))
    ]
    /// A derived color that needs to read on the body: in the dark theme,
    /// today's; in the light theme, the light capsule rule.
    function onBody(c) {
        return s.dark ? c : Qt.color(Tokens.adapt(c, false))
    }
    /// Outside recording, the waves take the state color (0 = capsule colors, 1
    /// = tone).
    property real toneMix: s.listening ? 0 : 1
    Behavior on toneMix { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    /// Done, error and notice: the waves settle on the line.
    readonly property bool settled: s.success || s.error || s.notice
    property real calm: s.settled ? 1 : 0
    Behavior on calm { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }

    function blend(a, b, k) {
        return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1)
    }
    /// The back variation, in the state color.
    readonly property color toneAlt: s.dark ? Qt.lighter(s.tone, 1.3) : Qt.darker(s.tone, 1.3)
    function waveColor(i) {
        return s.blend(s.baseColors[i], i === 1 ? s.toneAlt : s.tone, s.toneMix)
    }
    readonly property color glowColor: s.blend(s.accent, s.tone, s.toneMix)

    /// The crest of each wave: in the dark theme, the lightened and almost
    /// opaque color (the light catches the edge of the lens); in the light
    /// theme, the color itself, more opaque.
    function crest(i) {
        const c = s.waveColor(i)
        const a = s.waves[i].a
        return s.dark ? Qt.alpha(Qt.lighter(c, 1.35), Math.min(1, a + 0.3)) : Qt.alpha(c, Math.min(1, a + 0.38))
    }
    /// The core of the lens, translucent: the overlaps keep reading.
    function core(i) {
        return Qt.alpha(s.waveColor(i), s.waves[i].a * (s.dark ? 0.45 : 0.5))
    }

    /// The seal mark: dark on the light tones of the dark theme (and on the
    /// notice amber in the light theme), white on the deep tones of the light
    /// theme (Tokens.onTone).
    readonly property color markInk: Tokens.onTone(s.dark, s.tone)

    // ---- Time, phase and smoothed level -------------------------------------
    property real t: 0
    /// Phase of the waves, integrated frame by frame: the speed changes with
    /// the phase and with the voice without a jump (a duration changed in the
    /// middle of a lap would only take effect on the next lap).
    property real ph: 0
    /// Smoothed level: rises fast, falls slowly, without flickering between
    /// syllables.
    property real lv: 0
    /// Amplitude from 0 to 1, which chases the phase target.
    property real amp: 0

    function targetAmp(level, time) {
        if (s.recording) {
            return Math.min(0.95, 0.18 + 0.82 * level)
        }
        if (s.preparing) {
            // Below ~0.1 the lens ends up 1 to 2 px tall and reads as a step,
            // not as a wave.
            return 0.11 + 0.04 * Math.sin(time * 1.6)
        }
        if (s.working) {
            return 0.15
        }
        return 0
    }

    FrameAnimation {
        running: s.animating
        onTriggered: {
            const dt = Math.min(frameTime, 0.05)
            s.t += dt
            const target = s.recording ? s.level : 0
            s.lv += (target - s.lv) * (target > s.lv ? 0.38 : 0.07)
            const want = s.targetAmp(s.lv, s.t)
            s.amp += (want - s.amp) * (want > s.amp ? 0.3 : 0.09)
            const speed = s.recording ? 1.1 + 3.2 * s.lv : (s.working ? 1.4 : (s.preparing ? 0.3 : 0.5))
            s.ph += dt * speed
        }
    }
    // Still (gallery thumbnail): a nice, fixed instant, computed from the
    // requested level, without depending on the clock.
    readonly property real shownT: s.live ? s.t : 2.1
    readonly property real shownPh: s.live ? s.ph : 2.6
    readonly property real shownAmp: s.live ? s.amp : s.targetAmp(s.level, 2.1)

    // Frequency (cycles across the width), speed, phase and weight of each
    // wave.
    readonly property var waves: [
        { k: 1.55, v: 2.1, p: 0.0, w: 1.0, a: 0.66 },
        { k: 2.9, v: 2.7, p: 5.1, w: 0.6, a: 0.35 },
        { k: 2.25, v: -1.6, p: 1.9, w: 0.85, a: 0.55 },
        { k: 1.2, v: 1.3, p: 3.7, w: 0.75, a: 0.5 }
    ]
    readonly property int points: 60

    /// The points of a wave: the top curve and, on the way back, its mirror.
    /// Continuous coordinates: the curve moves every frame.
    function lens(i, w, h, time, phase, amplitude) {
        const wave = s.waves[i]
        const mid = h / 2
        // At full voice the middle lens gets close to the pill edge (the
        // envelope almost never matches the peak with the sine crest: measured
        // on the still frame, the wave used only half of the height with mid −
        // 2).
        const a = (mid + 2 * s.unit) * amplitude * wave.w
        // The wave "body" drifts slowly: the highest part is not always in the
        // middle, and each wave drifts at its own pace.
        const centre = 0.5 + 0.2 * Math.sin(time * (0.33 + 0.11 * i) + i * 1.7)
        const top = []
        const bottom = []
        for (let j = 0; j < s.points; ++j) {
            const u = j / (s.points - 1)
            const taper = Math.pow(Math.sin(Math.PI * u), 1.6)
            const d = (u - centre) / 0.22
            const env = taper * (0.32 + 0.68 * Math.exp(-0.5 * d * d))
            const y = a * env * Math.sin(2 * Math.PI * wave.k * u - phase * wave.v + wave.p)
            top.push(Qt.point(u * w, mid - y))
            bottom.push(Qt.point(u * w, mid + y))
        }
        bottom.reverse()
        return top.concat(bottom)
    }

    // ---- Body ---------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.9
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

        // Halo: a diffuse glow around the pill, which breathes with the voice.
        // The gradient reaches zero exactly at the circle of a square,
        // flattened afterwards into the ellipse (in a flattened rectangle it
        // would end before reaching zero and the edge would show as a straight
        // line). It extends 18 px above and below: it fades out within the 24
        // px slack of the window. In the light theme, half: light on white
        // turns into a smudge.
        Shape {
            id: halo
            readonly property real d: s.px(200)
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.35 + 0.5 * s.shownAmp + 0.25 * s.calm
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: halo.d / 2
                    centerY: halo.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: halo.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.glowColor, s.dark ? 0.42 : 0.22) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.glowColor, s.dark ? 0.16 : 0.07) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                xScale: (body.width + s.px(56)) / halo.d
                yScale: (body.height + s.px(36)) / halo.d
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

        // Pill: translucent midnight blue in the dark theme, lighter at the
        // top. In the light theme, opaque, from the white on top to the light
        // body from the tokens at the bottom: the wave colors are adapted to
        // 3.2:1 on that body, and with 0.97 opacity and the background at
        // #f3f2fc the accent dropped to 2.89:1 on a dark wallpaper (measured
        // with tools/design/measure.py).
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
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(0.10, 0.11, 0.17, 0.9) : "#ffffff" }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(0.04, 0.05, 0.09, 0.92) : Tokens.body(false) }
                }
                PathRectangle { width: pill.width; height: pill.height; radius: pill.height / 2 }
            }
        }

        // Inner light behind the waves: in their color, stronger with the
        // voice. It stays inside the pill (the ellipse fits in the useful
        // height). In the light theme it is a light tint, not fog: the waves
        // provide the color.
        Shape {
            id: inner
            readonly property real d: s.px(100)
            x: field.x + field.width / 2 - d / 2
            y: body.height / 2 - d / 2
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.25 + 0.6 * s.shownAmp + 0.45 * s.calm
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: inner.d / 2
                    centerY: inner.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: inner.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.glowColor, s.dark ? 0.38 : 0.14) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.glowColor, s.dark ? 0.14 : 0.05) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                }
                PathRectangle { width: inner.d; height: inner.d }
            }
            transform: Scale {
                origin.x: inner.d / 2
                origin.y: inner.d / 2
                xScale: (field.width + s.px(24)) / inner.d
                yScale: (body.height - s.px(10)) / inner.d
            }
        }

        // Edge line (ring of 1 physical px, even-odd rule between two rounded
        // rectangles). Dark: light on top, which almost disappears at the
        // bottom. Light: an ink thread that separates the pill from a white
        // wallpaper even without a shadow, in the color of the waves at the
        // bottom.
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
                    x2: 0
                    y2: rim.height
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(1, 1, 1, 0.2) : Qt.rgba(0.106, 0.086, 0.251, 0.12) }
                    GradientStop { position: 0.5; color: s.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0.106, 0.086, 0.251, 0.1) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, s.dark ? 0.22 : 0.4) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }

        // ---- The waves ----------------------------------------------------
        // Their width is what the text leaves: with a long message, they shrink
        // and the text gets the space.
        Item {
            id: field
            x: s.px(22)
            y: s.px(5)
            height: body.height - s.px(10)
            width: body.width - x - s.px(14) - info.width - s.px(22)
            Behavior on width { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }

            Shape {
                id: waveShape
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                // While settling, the waves fade out as the line lights up.
                opacity: 1 - 0.85 * s.calm
                visible: opacity > 0.01

                // From the back one to the front one: the variation (index 1)
                // at the back (in front, the lightest would wash the others out
                // into a gray), the capsule color on top. No outline: at the
                // ends the eight outlines stacked on the middle line and turned
                // into a white wire up to the edge. The volume comes from the
                // vertical gradient: the lens lights up (or, in the light
                // theme, gains ink) where it is tallest and stays translucent
                // in the middle.
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(1) }
                        GradientStop { position: 0.5; color: s.core(1) }
                        GradientStop { position: 0.92; color: s.crest(1) }
                    }
                    PathPolyline { path: s.lens(1, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(3) }
                        GradientStop { position: 0.5; color: s.core(3) }
                        GradientStop { position: 0.92; color: s.crest(3) }
                    }
                    PathPolyline { path: s.lens(3, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(2) }
                        GradientStop { position: 0.5; color: s.core(2) }
                        GradientStop { position: 0.92; color: s.crest(2) }
                    }
                    PathPolyline { path: s.lens(2, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(0) }
                        GradientStop { position: 0.5; color: s.core(0) }
                        GradientStop { position: 0.92; color: s.crest(0) }
                    }
                    PathPolyline { path: s.lens(0, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
            }

            // The middle line: a discreet thread that stitches the waves
            // together while recording; when settling, it becomes the line in
            // the state color. Still, it has an integer height and position (2
            // px, settled 3 px, at scale 1); only the transition between the
            // two is continuous.
            Shape {
                id: beam
                readonly property real exact: (2 + s.calm) * s.unit
                width: parent.width
                height: s.calm <= 0 ? s.px(2) : (s.calm >= 1 ? s.px(3) : exact)
                y: Math.round((parent.height - height) / 2)
                preferredRendererType: Shape.CurveRenderer
                opacity: 0.4 + 0.6 * s.calm
                ShapePath {
                    strokeColor: "transparent"
                    // Dark: light that lightens in the middle. Light: the color
                    // itself, full in the middle (lightening on the white would
                    // erase it).
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: beam.width
                        y2: 0
                        GradientStop { position: 0; color: Qt.alpha(s.glowColor, 0) }
                        GradientStop { position: 0.22; color: s.dark ? Qt.alpha(Qt.lighter(s.glowColor, 1.25), 0.45) : Qt.alpha(s.glowColor, 0.5) }
                        GradientStop { position: 0.5; color: s.dark ? Qt.lighter(s.glowColor, 1.5) : s.glowColor }
                        GradientStop { position: 0.78; color: s.dark ? Qt.alpha(Qt.lighter(s.glowColor, 1.25), 0.45) : Qt.alpha(s.glowColor, 0.5) }
                        GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                    }
                    PathRectangle { width: beam.width; height: beam.height; radius: beam.height / 2 }
                }
            }
            // Sheath of light around the settled line (a flattened ellipse,
            // which reaches zero at its own outline). In the light theme,
            // lighter.
            Shape {
                id: sheath
                readonly property real d: s.px(60)
                x: parent.width / 2 - d / 2
                y: parent.height / 2 - d / 2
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
                        GradientStop { position: 0; color: Qt.alpha(s.tone, s.dark ? 0.55 : 0.26) }
                        GradientStop { position: 0.4; color: Qt.alpha(s.tone, s.dark ? 0.2 : 0.09) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: sheath.d; height: sheath.d }
                }
                transform: Scale {
                    origin.x: sheath.d / 2
                    origin.y: sheath.d / 2
                    xScale: field.width * 0.95 / sheath.d
                    yScale: s.px(16) / sheath.d
                }
            }
        }

        // ---- The text, on the right ---------------------------------------
        Row {
            id: info
            anchors.right: parent.right
            anchors.rightMargin: s.px(22)
            // On the grid: centering by the anchor would give half a pixel with
            // an odd-height body (Large: 77 px).
            y: Math.round((body.height - height) / 2)
            spacing: s.px(8)
            /// What is left for the text after a minimum for the waves.
            readonly property real room: body.width - field.x - s.px(14) - s.px(22) - s.px(s.settled ? 64 : 110) - (glyph.visible ? glyph.width + spacing : 0)

            // State seal: a circle in its color with the mark. A shape, not a
            // Rectangle (the software renderer would make it octagonal).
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
                color: s.error ? Tokens.inkError(s.dark) : Tokens.ink(s.dark)
                font.pixelSize: s.px(14)
                font.weight: Font.DemiBold
                // Equal-width digits: the time does not jitter every tenth.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
