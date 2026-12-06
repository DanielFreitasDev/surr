import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Neon: a marquee sign. A black pill with a neon tube on the outline, mirrored
 * bars around the middle line (the light on top, the weaker reflection below)
 * and the text in a light tone of the color, with a glow.
 *
 * The glow does not use MultiEffect: it is a stack of strokes of the same
 * outline, from the widest and weakest to the thinnest and strongest, with the
 * almost white core tinted with the color. This way it looks the same in the
 * software renderer, and the widest stroke (30 px, half of it outside the tube)
 * fades out 11 px beyond the pill, within the 24 px slack. The text glow is
 * copies of it, with low alpha, offset by 1 px; no `layer`, which would blur at
 * the Large size.
 *
 * On appearing, the sign "turns on" (flickers and settles); working, a luminous
 * stretch runs around the tube; done, error and notice change the tube color
 * with a short flicker. The blinking is the identity of the style and stays
 * outside the motion table (CapsuleTokens.motion); the rest follows the table.
 *
 * Dark: the usual sign, with the plate shadow in two tinted layers. Light:
 * "daytime neon". Diffuse light on white turns into a smudge, so the tube is a
 * solid, high-chroma stroke (the color with neon saturation, dark just enough
 * to read on the light body), with a light thread inside it, the glass; the
 * halo becomes a short colored shadow that falls downward (the light comes from
 * above). The mirrored bars stay, solid, with the lighter reflection, and the
 * text is the color deepened to 5:1. The blinking stays in both.
 *
 * Pixel grid: measurements by px(); the light tube has an integer thickness and
 * its axis lands where the stroke covers whole lines; the bars have integer
 * width, in a strip of even height, and live they grow continuously (pixel
 * steps would make the voice jitter).
 */
CapsuleStyle {
    id: s

    designWidth: 360
    designHeight: 58

    // ---- Palette ----------------------------------------------------------
    /// Neon is saturated, lit color: the "transcribing" blue (#5a9fd4) and the
    /// notice amber are too dull for a tube, and come out vivid from here. A
    /// nearly gray color (the "White" of the swatches) stays as it is:
    /// saturating it would invent a hue the user did not choose.
    function neonize(col) {
        if (col.hslSaturation < 0.15) {
            return col
        }
        return Qt.hsla(col.hslHue, Math.max(col.hslSaturation, 0.9),
                       Math.min(0.62, Math.max(col.hslLightness, 0.55)), 1)
    }
    /// Daytime neon: the color (which arrives adapted to the theme) with neon
    /// saturation, and adapted again, because saturating in HSL changes the
    /// luminance. A nearly gray color stays as it is, for the same reason as
    /// neonize; the cutoff is 0.2 and not 0.15 because "White" arrives in the
    /// light theme as the graphite #3d3a4f (saturation 0.155), which saturated
    /// would become an indigo that nobody chose.
    function daylight(col) {
        if (col.hslSaturation < 0.2) {
            return Tokens.adapt(col, false)
        }
        return Tokens.adapt(Qt.hsla(col.hslHue, Math.max(col.hslSaturation, 0.9), col.hslLightness, 1), false)
    }
    readonly property bool byTone: s.working || s.success || s.error || s.notice
    readonly property color base: byTone ? s.tone : s.accent
    readonly property color c: s.dark ? neonize(base) : daylight(base)
    /// The core of the tube: a lit, almost white in the dark theme; in the
    /// light theme, the glass reflection, the lightened color.
    readonly property color cCore: Styles.mix(s.c, "#ffffff", s.dark ? 0.8 : 0.5)
    /// The text: in the dark theme, the lit, almost white color; in daytime
    /// neon, the color itself darkened (OKLCH) to 5:1 on the light body, to
    /// read as color and not as gray.
    readonly property color cText: s.dark ? Styles.mix(s.c, "#ffffff", 0.62) : Tokens.legibleOn(s.c, Tokens.body(false), 5, false)

    // ---- Tube energy (the sign flicker) -----------------------------------
    /// 0 = tube off (only the glass), 1 = lit. The color switches at once; the
    /// flicker on top hides the jump, as on a real sign.
    property real power: 1
    // The sign blinking: the identity of the style, outside the motion table
    // (CapsuleTokens.js, "Exceptions").
    SequentialAnimation {
        id: ignite
        PropertyAction { target: s; property: "power"; value: 0.05 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 35 }
        NumberAnimation { target: s; property: "power"; to: 0.2; duration: 40 }
        NumberAnimation { target: s; property: "power"; to: 0.95; duration: 30 }
        PauseAnimation { duration: 30 }
        NumberAnimation { target: s; property: "power"; to: 0.4; duration: 45 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 60 }
    }
    SequentialAnimation {
        id: blink
        NumberAnimation { target: s; property: "power"; to: 0.3; duration: 35 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 40 }
        NumberAnimation { target: s; property: "power"; to: 0.55; duration: 45 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 55 }
    }
    onShownChanged: {
        if (s.shown && s.live) {
            ignite.restart()
        }
    }
    onPhaseChanged: {
        if ((s.success || s.error || s.notice) && s.live && !ignite.running) {
            blink.restart()
        }
    }
    onLiveChanged: {
        if (!s.live) {
            ignite.stop()
            blink.stop()
            s.power = 1
        }
    }

    // ---- Time and smoothed level ------------------------------------------
    property real t: 0
    /// The level rises fast and falls slowly: the bars do not flicker between
    /// syllables.
    property real lv: 0
    /// Angle of the symbol arc and position of the stretch running on the tube,
    /// integrated frame by frame (the speed changes with the phase).
    property real spin: 0
    property real run: 0
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.38 : 0.09
            s.lv += (target - s.lv) * k
            s.spin = (s.spin + frameTime * (s.working ? 420 : 260)) % 360
            if (s.working) {
                s.run = (s.run + frameTime * 440 * s.unit) % tube.perimeter
            }
        }
    }
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3

    // ---- Body ---------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent
        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.96
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Plate: black in the dark theme, the light body from the tokens in the
        // light theme. Shadow in two tinted layers, like the Classic: the
        // ambient one comes from an identical plate underneath (the top one
        // covers the middle); only with a GPU. The border arrives already
        // blended with the body (opaque): the ShadowedRectangle paints the
        // border over the shadow, and a translucent border would let the light
        // wallpaper leak through in a ring.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: plate.color
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        Kirigami.ShadowedRectangle {
            id: plate
            anchors.fill: parent
            radius: height / 2
            color: s.dark ? Qt.rgba(0.02, 0.022, 0.03, 0.97) : Tokens.body(false)
            border.color: s.dark ? Qt.rgba(0.1, 0.105, 0.12, 0.97) : Tokens.edge(false)
            border.width: 1
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }

        // ---- The tube ---------------------------------------------------------
        Item {
            id: tube
            /// The thickness of the light tube (solid stroke), in whole pixels.
            readonly property int lineWidth: s.px(2.4)
            /// The stroke axis: with an odd thickness, at the middle of the
            /// pixel, so the stroke covers whole lines on the straight parts
            /// (sharp, not blurred).
            readonly property real inset: s.px(4) + (!s.dark && lineWidth % 2 ? 0.5 : 0)
            x: inset
            y: inset
            width: body.width - 2 * inset
            height: body.height - 2 * inset
            readonly property real r: height / 2
            readonly property real straight: width - 2 * r
            readonly property real perimeter: 2 * straight + 2 * Math.PI * r

            /// The point of the outline at `d` px from the start of the top
            /// straight, clockwise (for the stretch that runs).
            function pointAt(d) {
                const p = ((d % perimeter) + perimeter) % perimeter
                const cy = r
                if (p < straight) {
                    return Qt.point(r + p, 0)
                }
                if (p < straight + Math.PI * r) {
                    const a = -Math.PI / 2 + (p - straight) / r
                    return Qt.point(r + straight + r * Math.cos(a), cy + r * Math.sin(a))
                }
                if (p < 2 * straight + Math.PI * r) {
                    return Qt.point(r + straight - (p - straight - Math.PI * r), height)
                }
                const a = Math.PI / 2 + (p - 2 * straight - Math.PI * r) / r
                return Qt.point(r + r * Math.cos(a), cy + r * Math.sin(a))
            }

            // The tube glass, always visible: with low energy (during the
            // flicker) the tube looks off, not gone.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: s.dark ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0.106, 0.086, 0.251, 0.12)
                    strokeWidth: s.dark ? 2.4 * s.unit : tube.lineWidth
                    fillColor: "transparent"
                    PathRectangle { width: tube.width; height: tube.height; radius: tube.r }
                }
            }

            // The light: from the widest and weakest stroke to the core. The
            // alphas were chosen so that the sum falls off smoothly (no visible
            // step) and reaches zero at the edge of the widest stroke. In the
            // light theme, two copies of the color, wide and weak, offset
            // downward (the colored shadow that the tube casts on the plate),
            // the solid stroke and the glass thread, which sits on the top half
            // of the stroke (where the light from above hits).
            Repeater {
                model: s.dark ? [
                    { w: 30, a: 0.035, core: false, dy: 0 },
                    { w: 21, a: 0.055, core: false, dy: 0 },
                    { w: 13, a: 0.1, core: false, dy: 0 },
                    { w: 7.5, a: 0.2, core: false, dy: 0 },
                    { w: 4, a: 0.5, core: false, dy: 0 },
                    { w: 2.4, a: 1, core: false, dy: 0 },
                    { w: 1.1, a: 1, core: true, dy: 0 }
                ] : [
                    { w: 7, a: 0.12, core: false, dy: 3 },
                    { w: 4, a: 0.26, core: false, dy: 1.5 },
                    { w: 0, a: 1, core: false, dy: 0 },
                    { w: 0.8, a: 0.85, core: true, dy: -0.4 }
                ]
                Shape {
                    id: glowLayer
                    required property var modelData
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    opacity: s.power
                    ShapePath {
                        strokeColor: Qt.alpha(glowLayer.modelData.core ? s.cCore : s.c, glowLayer.modelData.a)
                        // w 0: the solid stroke of the light theme, at the full
                        // thickness.
                        strokeWidth: glowLayer.modelData.w > 0 ? glowLayer.modelData.w * s.unit : tube.lineWidth
                        fillColor: "transparent"
                        PathRectangle {
                            y: glowLayer.modelData.dy * s.unit
                            width: tube.width
                            height: tube.height
                            radius: tube.r
                        }
                    }
                }
            }

            // Working: a luminous stretch runs around the tube: the almost
            // white head and a tail that fades out. Only the head has the white
            // core; on the tail, dots every 4 px with just the color, or the
            // tail would read as beads in a row.
            Repeater {
                model: 16
                Shape {
                    id: spark
                    required property int index
                    readonly property bool head: index === 0
                    // In the light theme, smaller: the head is a white
                    // reflection that runs on the glass, and the tail thickens
                    // the stroke in the color.
                    readonly property real d: (s.dark ? (head ? 30 : 22 - index * 0.8) : (head ? 16 : 11 - index * 0.4)) * s.unit
                    readonly property point p: tube.pointAt(s.run - index * 4 * s.unit)
                    x: p.x - d / 2
                    y: p.y - d / 2
                    width: d
                    height: d
                    opacity: s.working ? s.power * (head ? 1 : 0.9 * Math.pow(1 - index / 16, 1.3)) : 0
                    Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                    visible: opacity > 0
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: spark.d / 2
                            centerY: spark.d / 2
                            focalX: centerX
                            focalY: centerY
                            centerRadius: spark.d / 2
                            GradientStop { position: 0; color: spark.head ? Qt.alpha("#ffffff", 0.95) : Qt.alpha(s.dark ? s.cCore : s.c, s.dark ? 0.5 : 0.7) }
                            GradientStop { position: s.dark ? 0.14 : 0.3; color: spark.head ? Qt.alpha(s.dark ? s.cCore : "#ffffff", 0.85) : Qt.alpha(s.c, s.dark ? 0.45 : 0.5) }
                            GradientStop { position: s.dark ? 0.38 : 0.55; color: Qt.alpha(s.c, s.dark ? 0.35 : 0.3) }
                            GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                        }
                        PathRectangle { width: spark.d; height: spark.d; radius: spark.d / 2 }
                    }
                }
            }
        }

        // ---- Symbol on the left ------------------------------------------------
        // At the center of the left semicircle of the tube.
        Item {
            id: sign
            x: Math.round(tube.x + tube.r - width / 2)
            y: Math.round((body.height - height) / 2)
            width: s.px(24)
            height: width
            /// The symbols are drawn on a 24 grid and scaled.
            readonly property real k: width / 24
            function pt(x, y) {
                return Qt.point(x * k, y * k)
            }

            // Recording: a lit dot that pulses with the voice. In the light
            // theme, a solid dot (the light core would vanish on the white)
            // with the short colored shadow right below it, like the tube.
            Shape {
                id: dotShadow
                readonly property real d: 16 * s.unit
                anchors.centerIn: parent
                anchors.verticalCenterOffset: 2 * s.unit
                width: d
                height: d
                visible: s.recording && !s.dark
                opacity: s.power
                scale: 0.75 + 0.4 * s.shownLevel
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: dotShadow.d / 2
                        centerY: dotShadow.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: dotShadow.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.c, 0.32) }
                        GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                    }
                    PathRectangle { width: dotShadow.d; height: dotShadow.d; radius: dotShadow.d / 2 }
                }
            }
            Shape {
                id: dot
                readonly property real d: (s.dark ? 30 : 13) * s.unit
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.recording
                opacity: s.power
                scale: 0.75 + 0.4 * s.shownLevel
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: dot.d / 2
                        centerY: dot.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: dot.d / 2
                        GradientStop { position: 0; color: s.dark ? s.cCore : s.c }
                        GradientStop { position: s.dark ? 0.17 : 0.85; color: s.dark ? s.cCore : s.c }
                        GradientStop { position: s.dark ? 0.24 : 0.95; color: Qt.alpha(s.c, s.dark ? 0.85 : 0.4) }
                        GradientStop { position: s.dark ? 0.45 : 0.97; color: Qt.alpha(s.c, s.dark ? 0.2 : 0.2) }
                        GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                    }
                    PathRectangle { width: dot.d; height: dot.d; radius: dot.d / 2 }
                }
            }

            // Arc (preparing, working) and the outcome symbols, drawn as a tube
            // too: wide weak stroke, color stroke and light core. In the light
            // theme, like the daytime tube: short colored shadow below and the
            // solid stroke.
            Repeater {
                model: s.dark ? [
                    { w: 8, a: 0.16, core: false, dy: 0 },
                    { w: 4.5, a: 0.38, core: false, dy: 0 },
                    { w: 2.2, a: 1, core: false, dy: 0 },
                    { w: 0.9, a: 1, core: true, dy: 0 }
                ] : [
                    { w: 4, a: 0.2, core: false, dy: 1.5 },
                    { w: 2.2, a: 1, core: false, dy: 0 }
                ]
                Shape {
                    id: glyph
                    required property var modelData
                    width: sign.width
                    height: sign.height
                    y: modelData.dy * s.unit
                    preferredRendererType: Shape.CurveRenderer
                    opacity: s.power
                    readonly property color ink: Qt.alpha(modelData.core ? s.cCore : s.c, modelData.a)
                    readonly property bool arc: s.preparing || s.working

                    ShapePath {
                        strokeColor: glyph.arc ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: 12 * sign.k
                            centerY: 12 * sign.k
                            radiusX: 9 * sign.k
                            radiusY: 9 * sign.k
                            startAngle: s.live ? s.spin : 30
                            sweepAngle: 250
                        }
                    }
                    ShapePath {
                        strokeColor: s.success ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        PathPolyline { path: [sign.pt(5.5, 12.5), sign.pt(10, 17), sign.pt(18.5, 7.5)] }
                    }
                    ShapePath {
                        strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: s.notice ? [sign.pt(12, 10.5), sign.pt(12, 18.5)] : [sign.pt(12, 5), sign.pt(12, 14)] }
                    }
                    ShapePath {
                        strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                        strokeWidth: (glyph.modelData.w + 0.8) * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: s.notice ? [sign.pt(12, 5.6), sign.pt(12, 5.7)] : [sign.pt(12, 18.6), sign.pt(12, 18.7)] }
                    }
                }
            }
        }

        // ---- Mirrored bars -------------------------------------------------
        // On top of the middle line, the light; below it, its reflection,
        // weaker, like neon over a dark counter. Each bar is a wide translucent
        // stroke (the glow) with a light core. In the light theme, the glow
        // disappears (on the white it would be a smudge): the bar is the solid
        // color and the reflection, the color at 32 %.
        //
        // On the grid: the strip has an even height and the middle thread
        // occupies the pixel row `mid`, with 1 px of slack up to the top bar
        // and the bottom bar.
        Item {
            id: bars
            readonly property int count: 28
            readonly property int slot: s.px(7)
            readonly property int barWidth: s.px(3)
            readonly property int gap: s.px(1)
            readonly property int mid: height / 2
            x: s.px(54)
            y: Math.round((body.height - height) / 2)
            width: count * slot - (slot - barWidth)
            height: s.even(48)
            opacity: s.recording ? s.power : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
            visible: opacity > 0

            // The middle line: a 1 px thread of light that fades out at the
            // ends.
            Rectangle {
                x: -s.px(6)
                width: bars.width + s.px(12)
                height: 1
                y: bars.mid
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.c, s.dark ? 0.4 : 0.45) }
                    GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                }
            }

            Repeater {
                model: bars.count
                Item {
                    id: bar
                    required property int index
                    readonly property real u: index / (bars.count - 1)
                    /// Taller in the middle, like a voice; the ends do not
                    /// reach zero, or the short bars would read as a row of
                    /// dots.
                    readonly property real envelope: 0.3 + 0.7 * Math.pow(Math.sin(Math.PI * (0.06 + 0.88 * u)), 1.3)
                    // Wide waves (neighbors alike) and a thin one, for texture:
                    // it reads as a voice, not as noise.
                    readonly property real speech: {
                        const tt = s.shownTime
                        return 0.55 + 0.26 * Math.sin(tt * 6.4 - index * 0.38)
                                + 0.15 * Math.sin(tt * 2.9 + index * 0.23)
                                + 0.06 * Math.sin(tt * 11.7 - index * 0.71)
                    }
                    /// Half height (to each side of the middle line), at scale
                    /// 1.
                    readonly property real exact: 2 + s.shownLevel * 17 * envelope * speech
                    /// Live, continuous (the voice runs every frame); still, in
                    /// whole pixels.
                    readonly property real half: s.live && s.recording ? exact * s.unit : s.px(exact)
                    readonly property real mirror: s.live && s.recording ? 0.8 * exact * s.unit : s.px(0.8 * exact)
                    x: index * bars.slot
                    width: bars.barWidth
                    height: bars.height

                    // Light (on top).
                    Rectangle {
                        visible: s.dark
                        x: -s.px(2)
                        y: lightCore.y - s.px(2)
                        width: bar.width + s.px(4)
                        height: bar.half + s.px(4)
                        radius: width / 2
                        color: Qt.alpha(s.c, 0.3)
                    }
                    Rectangle {
                        id: lightCore
                        y: bars.mid - bars.gap - bar.half
                        width: bar.width
                        height: bar.half
                        radius: width / 2
                        color: s.dark ? s.cCore : s.c
                    }
                    // Reflection (below): the same bar, weaker and shorter.
                    Rectangle {
                        visible: s.dark
                        x: -s.px(2)
                        y: mirrorCore.y - s.px(2)
                        width: bar.width + s.px(4)
                        height: bar.mirror + s.px(4)
                        radius: width / 2
                        color: Qt.alpha(s.c, 0.14)
                    }
                    Rectangle {
                        id: mirrorCore
                        y: bars.mid + 1 + bars.gap
                        width: bar.width
                        height: bar.mirror
                        radius: width / 2
                        color: Qt.alpha(s.c, s.dark ? 0.6 : 0.32)
                    }
                }
            }
        }

        // ---- Text -----------------------------------------------------------
        // Text glow: copies with low alpha, offset by 1 px around (and 1.5 px
        // on the diagonals, weaker). Real text, sharp at any size; the copy
        // disappears together with the tube energy. In the light theme, a
        // single copy, in the color, 1 px below: the short colored shadow of
        // the tube, now on the text.
        Item {
            id: caption
            x: s.recording ? bars.x + bars.width + s.px(16) : bars.x
            Behavior on x { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
            width: body.width - x - s.px(30)
            height: body.height
            /// The top of the text, rounded: half a pixel would blur the
            /// letters.
            readonly property int textY: Math.round((height - mainText.height) / 2)

            Repeater {
                model: s.dark ? [
                    { dx: -1, dy: 0, a: 0.3 }, { dx: 1, dy: 0, a: 0.3 },
                    { dx: 0, dy: -1, a: 0.3 }, { dx: 0, dy: 1, a: 0.3 },
                    { dx: -1.5, dy: -1.5, a: 0.12 }, { dx: 1.5, dy: -1.5, a: 0.12 },
                    { dx: -1.5, dy: 1.5, a: 0.12 }, { dx: 1.5, dy: 1.5, a: 0.12 }
                ] : [
                    { dx: 0, dy: 1, a: 0.22 }
                ]
                Text {
                    required property var modelData
                    x: modelData.dx * s.unit
                    y: caption.textY + modelData.dy * s.unit
                    width: caption.width
                    text: s.label
                    color: Qt.alpha(s.c, modelData.a * s.power)
                    font: mainText.font
                    elide: Text.ElideRight
                }
            }
            Text {
                id: mainText
                y: caption.textY
                width: caption.width
                text: s.label
                color: s.cText
                opacity: 0.4 + 0.6 * s.power
                font.pixelSize: s.px(14)
                font.weight: Font.DemiBold
                font.letterSpacing: 0.4 * s.unit
                // Equal-width digits: the time does not jitter every tenth.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
