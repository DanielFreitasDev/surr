import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Light glass: a frosted white pill, made for light wallpapers. A translucent
 * white body with a vertical gradient (the top catches more light), a white
 * inner hairline that draws the thickness of the glass, a very thin opaque
 * outline and a large, soft, low-alpha shadow: the way of the light panels of
 * macOS and Windows 11, without the blur (which the capsule does not have).
 *
 * On the left, a badge tells the state: a dot with a halo while recording, a
 * spinning arc while preparing, three bouncing dots while working, and at the
 * end a check mark, "!" and "i" in soft-colored badges. In the middle, capsule
 * bars in a gradient from the chosen color to a lighter tone; on the right,
 * the time in tabular digits.
 *
 * Light: the usual white glass (it is its theme). Dark: "smoked glass", a
 * rereading of the same material in low light: translucent dark glass (93 %,
 * the body holds the contrast on any wallpaper), the same frosting, the same
 * highlight line on top and the same thickness hairline, now in low white, and
 * light ink. It is not the light theme inverted: the light still comes from
 * above, and what was a large shadow becomes a short contact shadow (in the
 * dark theme the shadow nearly disappears; what separates it is the hairline).
 *
 * Pixel grid: every measurement goes through px(); the live bars have a
 * continuous height (they follow the voice on every frame) and, when still,
 * sit on the grid.
 *
 * Everything is a shape, a Shapes gradient or the ShadowedRectangle: it looks
 * the same on the software renderer, with no MultiEffect, and the text never
 * goes to a texture.
 */
CapsuleStyle {
    id: s

    designWidth: 330
    designHeight: 60

    // ---- Palette ----------------------------------------------------------
    /// The glass. Light: 91 % white (it was 87 %; over a dark wallpaper
    /// #0f1d33 the error text fell to 4.2:1, and at 91 % it is 4.6:1; more
    /// than that and the glassy look is lost). Dark: smoked at 93 %, which over
    /// a white wallpaper still leaves the body at #282730 (text 13:1).
    readonly property color glassColor: s.dark ? Qt.rgba(0.094, 0.090, 0.129, 0.93)
                                               : Qt.rgba(0.972, 0.970, 0.988, 0.91)
    /// The body on the worst wallpaper (measured: the glass composited over
    /// #0f1d33 in the light theme and over #ffffff in the dark one). Against it
    /// the contrast of whatever the style derives from the chosen color is guaranteed.
    readonly property color worstBody: s.dark ? "#282730" : "#e3e4ea"
    /// Opaque outline, already mixed (the ShadowedRectangle paints it over the
    /// shadow, and a translucent one would let the wallpaper leak into a ring).
    readonly property color rimEdge: s.dark ? "#3b3946" : "#d6d3e4"
    /// The chosen color as a shape (dot, arc, bars): at 3:1 over the worst
    /// body. The theme's accent is measured against the solid body (#212126);
    /// the smoked glass over a white wallpaper is a bit lighter, and the style's
    /// violet would fall to 2.99:1 (it comes out #6f57fc, 3.1:1). In the light
    /// theme it is unchanged.
    readonly property color mark: s.atLeast(s.accent, s.worstBody, 3.0)
    /// The light end of the bars' gradient: the chosen color, lighter and
    /// less saturated (so it does not turn neon), but still at 3:1 over the
    /// worst body. The earlier mix (48 % white) gave 2.2:1 in the light theme.
    readonly property color accentLight: s.atLeast(Styles.mix(s.mark, "#ffffff", 0.48), s.worstBody, 3.0)
    /// The state tone as a shape over the body (the "working" dots): at
    /// 3:1 over the worst body, like the chosen color.
    readonly property color toneMark: s.atLeast(s.tone, s.worstBody, 3.0)
    /// The badge background (the glass with the tone on top, 14 % in the light
    /// theme and 16 % in the dark one) on the worst wallpaper, and the tone at
    /// 3:1 over it: the check mark and the error and notice signs. The notice
    /// amber in the light theme (3.2:1 over the solid body) fell to 2.69:1 over
    /// the badge on the black wallpaper, on the GPU (tst_contraste.qml); the
    /// other tones already pass and come out unchanged.
    readonly property color sealWorst: Styles.mix(s.worstBody, s.tone, s.dark ? 0.16 : 0.14)
    readonly property color toneOnSeal: s.atLeast(s.tone, s.sealWorst, 3.0)
    /// Caption per phase: error and notice in the window's text tones.
    readonly property color captionColor: s.error ? Tokens.inkError(s.dark)
                                                  : (s.notice ? Tokens.inkNotice(s.dark) : Tokens.ink(s.dark))

    /// The color `c` with contrast `target` over `bg`: the same hue, the
    /// lightness moved only as much as needed, upward in the dark theme and
    /// downward in the light one (Tokens.legibleOn).
    function atLeast(c, bg, target) {
        return Tokens.legibleOn(c, bg, target, s.dark)
    }

    // ---- Time and smoothed level -------------------------------------------
    property real t: 0
    /// The level rises fast and falls slowly: the bars do not flicker between syllables.
    property real lv: 0
    FrameAnimation {
        running: s.animating && (s.listening || s.working)
        onTriggered: {
            s.t += frameTime
            const target = s.recording ? s.level : 0
            const k = target > s.lv ? 0.32 : 0.07
            s.lv += (target - s.lv) * k
        }
    }
    // Still (thumbnail): a fixed, pretty instant of the recording.
    readonly property real shownLevel: s.live ? lv : (s.recording ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.15

    // ---- Body ---------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.94
        transform: Translate {
            id: nudge
            y: s.shown ? 0 : 8 * s.unit
            Behavior on y { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Error: a quick "no" shake, side to side.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: nudge; property: "x"; to: -4 * s.unit; duration: 55 }
            NumberAnimation { target: nudge; property: "x"; to: 3 * s.unit; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: -1.5 * s.unit; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: 0; duration: 80 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Ambient shadow, in its own layer underneath. Transparent body:
        // the glass is translucent, and a second body underneath would make it
        // nearly opaque. Light: the glass's large shadow (18 + 4 = 22 px, within
        // the 24 px margin), in the window's violet ink. Dark: the tokens'
        // ambient shadow, which nearly disappears.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: s.px(s.dark ? Tokens.shadowSize(true, "ambient") : 18)
            shadow.yOffset: s.px(s.dark ? Tokens.shadowY(true, "ambient") : 4)
            shadow.color: s.dark ? Tokens.shadowColor(true, "ambient") : Qt.rgba(0.165, 0.125, 0.376, 0.16)
        }

        // Glass, outline and the contact shadow (short, a little denser:
        // it settles the pill).
        Kirigami.ShadowedRectangle {
            id: glass
            anchors.fill: parent
            radius: height / 2
            color: s.glassColor
            border.width: 1
            border.color: s.rimEdge
            shadow.size: s.px(s.dark ? Tokens.shadowSize(true, "contact") : 6)
            shadow.yOffset: s.px(s.dark ? Tokens.shadowY(true, "contact") : 2)
            shadow.color: s.dark ? Tokens.shadowColor(true, "contact") : Qt.rgba(0.165, 0.125, 0.376, 0.10)
        }

        // Light from above: the top of the glass lighter, fading out by the
        // middle. In the smoked glass the same light, low: strong white would
        // light up the dark glass.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.10 : 0.62) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, s.dark ? 0.025 : 0.12) }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(1, 1, 1, 0) : Qt.rgba(0.93, 0.92, 0.97, 0.10) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
            }
        }

        // Inner hairline: the thickness of the glass. A 1 px ring (odd-even),
        // strong on top and nearly gone at the bottom, just inside the outline.
        // In the smoked glass it is the highlight line on top that says "this floats".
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
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.24 : 0.95) }
                    GradientStop { position: 0.45; color: Qt.rgba(1, 1, 1, s.dark ? 0.05 : 0.35) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, s.dark ? 0.08 : 0.55) }
                }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
                PathRectangle { x: 2; y: 2; width: rim.width - 4; height: rim.height - 4; radius: (rim.height - 4) / 2 }
            }
        }

        // ---- State badge ---------------------------------------------------
        Item {
            id: badge
            x: s.px(16)
            anchors.verticalCenter: parent.verticalCenter
            width: s.px(28)
            height: width

            // Halo of the recording dot: breathes with the voice. A gradient on a
            // circle that reaches zero exactly at its edge (no hard edge).
            Shape {
                id: halo
                readonly property real d: s.px(40)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.listening
                preferredRendererType: Shape.CurveRenderer
                opacity: s.recording ? 0.45 + s.shownLevel * 0.55 : 0.3
                scale: s.recording ? 0.7 + s.shownLevel * 0.4 : 0.6
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: halo.d / 2
                        centerY: halo.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: halo.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.mark, s.dark ? 0.5 : 0.42) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.mark, s.dark ? 0.18 : 0.16) }
                        GradientStop { position: 1; color: Qt.alpha(s.mark, 0) }
                    }
                    PathRectangle { width: halo.d; height: halo.d; radius: halo.d / 2 }
                }
            }

            // Dot: a shape with a gradient (a Rectangle with a gradient comes out
            // octagonal at this size on the software renderer).
            Shape {
                id: dot
                readonly property real d: s.px(11)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.listening
                preferredRendererType: Shape.CurveRenderer
                scale: s.preparing ? 0.72 : 1
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: dot.d * 0.36
                        centerY: dot.d * 0.32
                        focalX: centerX
                        focalY: centerY
                        centerRadius: dot.d * 0.82
                        GradientStop { position: 0; color: Styles.mix(s.mark, "#ffffff", 0.35) }
                        GradientStop { position: 1; color: s.mark }
                    }
                    PathRectangle { width: dot.d; height: dot.d; radius: dot.d / 2 }
                }
            }

            // Preparing: a thin arc spins around the dot.
            Shape {
                id: arc
                readonly property real d: s.px(24)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.preparing
                preferredRendererType: Shape.CurveRenderer
                RotationAnimation on rotation {
                    running: s.preparing && s.animating
                    from: 0
                    to: 360
                    duration: 950
                    loops: Animation.Infinite
                }
                ShapePath {
                    strokeColor: Qt.alpha(s.mark, 0.85)
                    strokeWidth: 1.8 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 2 * s.unit
                        radiusY: radiusX
                        startAngle: -90
                        sweepAngle: 250
                    }
                }
            }

            // Working: three bouncing dots, one after the other.
            Row {
                anchors.centerIn: parent
                spacing: s.px(3.5)
                visible: s.working
                Repeater {
                    model: 3
                    Rectangle {
                        id: hop
                        required property int index
                        width: s.px(6)
                        height: width
                        radius: width / 2
                        color: s.toneMark
                        // Each dot bounces half a sine, out of phase with its neighbor.
                        readonly property real phaseT: s.shownTime * 5.2 - index * 0.9
                        readonly property real lift: Math.max(0, Math.sin(phaseT))
                        y: -lift * 5 * s.unit
                        opacity: 0.55 + lift * 0.45
                    }
                }
            }

            // End badge: a soft-colored disc, with the sign in the strong color.
            Shape {
                id: seal
                readonly property real d: s.px(26)
                /// The check mark was drawn on a 26 px badge.
                readonly property real k: d / 26
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.success || s.error || s.notice
                preferredRendererType: Shape.CurveRenderer
                scale: visible ? 1 : 0.6
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                // A 1 physical px hairline, in the middle of the pixel.
                ShapePath {
                    strokeColor: Qt.alpha(s.tone, s.dark ? 0.36 : 0.28)
                    strokeWidth: 1
                    fillColor: Qt.alpha(s.tone, s.dark ? 0.16 : 0.14)
                    PathRectangle { x: 0.5; y: 0.5; width: seal.d - 1; height: seal.d - 1; radius: (seal.d - 1) / 2 }
                }
                // Drawn check mark (the ✓ glyph changes from font to font).
                ShapePath {
                    strokeColor: s.success ? s.toneOnSeal : "transparent"
                    strokeWidth: 2.2 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    startX: 8 * seal.k
                    startY: 13.4 * seal.k
                    PathLine { x: 11.6 * seal.k; y: 17 * seal.k }
                    PathLine { x: 18.4 * seal.k; y: 9.4 * seal.k }
                }
                Text {
                    anchors.centerIn: parent
                    visible: s.error || s.notice
                    text: s.error ? "!" : "i"
                    color: s.toneOnSeal
                    font.pixelSize: s.px(14)
                    font.weight: Font.Black
                }
            }
        }

        // ---- Bars ------------------------------------------------------------
        // 26 capsule bars, from the tone of the chosen color (left) to the
        // lightest (right), mirrored on the middle line. A flat color per bar:
        // a Rectangle with a gradient would come out octagonal in software. 3 px
        // wide with a 3 px gap, like the Classic and the Aurora (they were 3.5 px,
        // which in software fell on 3 and 4 alternately).
        Row {
            id: bars
            x: s.px(56)
            anchors.verticalCenter: parent.verticalCenter
            height: s.even(34)
            spacing: s.px(3)
            readonly property int count: 26
            // Recording only: while preparing, the text takes the place (the
            // dimmed bars and the "Preparing…" competed for the same strip).
            opacity: s.recording ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Repeater {
                model: bars.count
                Rectangle {
                    required property int index
                    readonly property real u: index / (bars.count - 1)
                    /// Taller in the middle, like a voice.
                    readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.1 + 0.8 * u)), 1.2)
                    readonly property real speech: {
                        const tt = s.shownTime
                        return 0.56 + 0.24 * Math.sin(tt * 6.0 - index * 0.42)
                                + 0.14 * Math.sin(tt * 2.4 + index * 0.27)
                                + 0.06 * Math.sin(tt * 12.5 - index * 0.8)
                    }
                    readonly property real exact: s.recording ? 3.5 + s.shownLevel * 30 * envelope * speech : 3.5
                    width: s.px(3)
                    radius: width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    // Live, continuous (pixel steps would make the wave
                    // tremble); still, on the grid.
                    height: s.live && s.recording ? exact * s.unit : s.even(exact)
                    color: Styles.mix(s.mark, s.accentLight, u)
                    Behavior on height {
                        enabled: !s.live || !s.recording
                        NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic }
                    }
                }
            }
        }

        // ---- Text ----------------------------------------------------------------
        // While recording, the time stays on the right, in digits of equal width
        // (it does not jitter every tenth); in the other phases the text comes
        // close to the badge and takes the rest of the pill, with elide.
        Text {
            id: caption
            // Half a pixel below center (the optical alignment from before),
            // rounded: text at a fractional y comes out blurry.
            y: Math.round((body.height - height) / 2 + 0.5 * s.unit)
            readonly property real leftX: s.px(54)
            readonly property real rightMargin: s.px(24)
            x: s.recording ? parent.width - rightMargin - width : leftX
            // Fixed width for the time (right-aligned): depending on the implicitWidth
            // caused a binding loop when the font changed between phases.
            width: s.recording ? s.px(100) : parent.width - leftX - rightMargin
            horizontalAlignment: s.recording ? Text.AlignRight : Text.AlignLeft
            text: s.label
            color: s.preparing ? Tokens.inkSoft(s.dark) : s.captionColor
            font.pixelSize: s.px(s.recording ? 14 : 13)
            font.weight: s.recording ? Font.Medium : Font.DemiBold
            font.letterSpacing: s.recording ? 0.2 * s.unit : 0
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
