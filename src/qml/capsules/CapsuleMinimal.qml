import QtQuick
import QtQuick.Shapes
import "CapsuleTokens.js" as Tokens

/*
 * Minimal: only the essentials, almost invisible. A small glass pill with a
 * one-pixel border, a dot and the time. The dot has an aura that grows
 * slightly with the voice: it is the only sign that the microphone is
 * listening.
 *
 *   recording    ~104 × 30  dot with aura + time (tabular digits)
 *   preparing    the text   hollow ring that breathes + "Preparing…"
 *   working      the text   the dot becomes a small spinning arc
 *   done         the text   small check mark that draws itself
 *   error/notice up to 320  "!" or "i" in a thin ring + the message (elided)
 *
 * Dark: the usual dark glass (76 %). Light: frosted white glass, with the
 * same violet-white as the capsule's light body (CapsuleTokens.body), which
 * disappears on a light wallpaper and lets the border draw the pill; ink in
 * the window's text color.
 *
 * The body is translucent, so the contrast is measured on the body already
 * composited over the least favorable wallpaper: dark glass over white
 * (#474748) and light over black (#d8d7db). The light one needs 86 %: at 76 %
 * (the same weight as the dark one), the secondary text fell to 3.9:1 over the
 * lab's night blue. The dot and the state signs go through legible(), which
 * moves only the lightness until 3:1 over that composited body.
 *
 * The pill grows only as much as the text needs, with a fast curve and no
 * spring: here the motion is precise, not playful (so it appears with the
 * rise of the shared table, without the exaggeration of the pop). The content
 * switches with a cross-fade. Measurements through px(). No MultiEffect:
 * shapes, gradients and flat colors look the same on the software renderer.
 */
CapsuleStyle {
    id: s

    designWidth: 320
    designHeight: 32

    // ---- Measurements and colors -------------------------------------------
    readonly property int maxWidth: s.px(320)
    readonly property int pad: s.px(14)

    /// The glass opacity (see the header: 86 % in the light theme, for the contrast).
    readonly property real glass: s.dark ? 0.76 : 0.86
    readonly property color bodyColor: s.dark ? Qt.rgba(0.05, 0.05, 0.06, s.glass) : Qt.rgba(0.984, 0.98, 1, s.glass)
    /// The border has the same alpha as the body, just lighter (dark) or
    /// darker (light): on a wallpaper of the same tone it does not become a
    /// washed-out ring, and on the opposite one it draws the outline precisely.
    readonly property color edgeColor: s.dark ? Qt.rgba(0.34, 0.34, 0.38, s.glass) : Qt.rgba(0.80, 0.788, 0.863, s.glass)
    // Over the body composited on the least favorable wallpaper: dark
    // 7.9:1 and 4.8:1; light 12.0:1 and 4.7:1.
    readonly property color ink: s.dark ? "#ececf0" : Tokens.ink(false)
    readonly property color inkSoft: s.dark ? "#b9b9c2" : Tokens.inkSoft(false)
    /// Error: dark 6.6:1. Light: the window's red (#c0283c) gave 4.0:1
    /// over the glass composited on black; this one, the same hue but deeper, 5.2:1.
    readonly property color inkError: s.dark ? "#ffcdc9" : "#a51d31"

    /// The body as it ends up over the least favorable wallpaper
    /// (dark over white, light over black), in sRGB: that is how the
    /// compositor blends it.
    readonly property var worstBody: {
        const back = s.dark ? 1 : 0
        const a = s.glass
        return [s.bodyColor.r * a + back * (1 - a), s.bodyColor.g * a + back * (1 - a),
                s.bodyColor.b * a + back * (1 - a)]
    }
    /// The color of a state shape (dot, arc, check, sign) that reads at
    /// 3:1 over the glass on any wallpaper: the same hue, with the
    /// lightness (OKLCH) moved only as much as needed (Tokens.legibleOn), as
    /// Tokens.adapt does against the opaque body. The default red in the dark
    /// theme goes from 2.4:1 to 3:1 over the glass on white (a little
    /// lighter); in the light theme, it darkens.
    function legible(c) {
        return Tokens.legibleOn(c, Tokens.hex(s.worstBody), 3.0, s.dark)
    }
    readonly property color dotColor: s.legible(s.accent)

    readonly property int targetWidth: Math.round(
        s.recording ? Math.max(s.px(104), recRow.implicitWidth + 2 * s.pad + s.px(4))
        : s.preparing ? prepRow.implicitWidth + 2 * s.pad
        : s.working ? workRow.implicitWidth + 2 * s.pad
        : s.success ? doneRow.implicitWidth + 2 * s.pad + s.px(2)
        : (s.error || s.notice) ? Math.min(s.maxWidth, alertRow.implicitWidth + 2 * s.pad)
        : s.px(84))

    // ---- Time and smoothed level -------------------------------------------
    property real t: 0
    /// The level rises fast and falls slowly: the aura does not flicker between syllables.
    property real lv: 0
    /// Angle of the "working" arc, integrated: speed without jumps.
    property real arcAngle: -90
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.3 : 0.07
            s.lv += (target - s.lv) * k
            if (s.working) {
                s.arcAngle = (s.arcAngle + frameTime * 300) % 360
            }
        }
    }
    // Still (thumbnail): the aura at a fixed, representative level.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)

    // ---- The pill -----------------------------------------------------------
    Item {
        id: pill
        anchors.centerIn: parent
        // Even height: the centered content is symmetric around the middle.
        height: s.even(30)
        property real bodyWidth: s.targetWidth
        Behavior on bodyWidth { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
        width: bodyWidth

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.94
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        transform: Translate {
            y: s.shown ? 0 : 3 * s.unit
            Behavior on y { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }

        // The glass and the 1 physical px border (it does not scale: it is a hairline).
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: s.bodyColor
            border.width: 1
            border.color: s.edgeColor
        }

        // Each pane freezes its own text when it leaves the scene: the label
        // changes with the phase, and the pane that is going away does not show the other's.

        // Recording: dot with aura + time.
        Item {
            id: recPane
            readonly property bool on: s.recording
            property string text: ""
            Binding on text { when: recPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: recRow
                anchors.centerIn: parent
                spacing: s.px(8)

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(7)
                    height: width
                    // Aura: a gradient that reaches zero at the circle inscribed
                    // in the square (it never shows an edge); it grows with the
                    // level. Lighter in the light theme: over white, light turns into a stain.
                    Shape {
                        id: aura
                        readonly property real d: s.px(24)
                        anchors.centerIn: parent
                        width: d
                        height: d
                        preferredRendererType: Shape.CurveRenderer
                        opacity: (s.dark ? 0.25 : 0.18) + s.shownLevel * (s.dark ? 0.6 : 0.42)
                        scale: 0.5 + s.shownLevel * 0.6
                        ShapePath {
                            strokeColor: "transparent"
                            fillGradient: RadialGradient {
                                centerX: aura.d / 2
                                centerY: aura.d / 2
                                focalX: centerX
                                focalY: centerY
                                centerRadius: aura.d / 2
                                GradientStop { position: 0; color: Qt.alpha(s.dotColor, 0.7) }
                                GradientStop { position: 0.4; color: Qt.alpha(s.dotColor, 0.25) }
                                GradientStop { position: 1; color: Qt.alpha(s.dotColor, 0) }
                            }
                            PathRectangle { width: aura.d; height: aura.d }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: s.dotColor
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: recPane.text
                    color: s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.2 * s.unit
                    // Digits of equal width: the time does not jitter every tenth.
                    font.features: { "tnum": 1 }
                }
            }
        }

        // Preparing: hollow ring that breathes (the microphone has not opened yet).
        Item {
            id: prepPane
            readonly property bool on: s.preparing
            property string text: ""
            Binding on text { when: prepPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: prepRow
                anchors.centerIn: parent
                spacing: s.px(8)

                Rectangle {
                    id: ring
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(7)
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: s.dotColor
                    border.width: 1.3 * s.unit
                    SequentialAnimation on opacity {
                        running: s.preparing && s.animating
                        loops: Animation.Infinite
                        NumberAnimation { to: 0.35; duration: 560; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1.0; duration: 560; easing.type: Easing.InOutSine }
                    }
                    Connections {
                        target: s
                        function onPreparingChanged() {
                            if (!s.preparing) {
                                ring.opacity = 1
                            }
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: prepPane.text
                    color: s.inkSoft
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
                }
            }
        }

        // Working: the dot becomes a small spinning arc.
        Item {
            id: workPane
            readonly property bool on: s.working
            property string text: ""
            property color tint: s.tone
            Binding on text { when: workPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on tint { when: workPane.on; value: s.tone; restoreMode: Binding.RestoreNone }
            /// Dark: the lightened tone, as always; light: the full tone. Both
            /// go through legible() against the composited glass.
            readonly property color ink: s.legible(s.dark ? Qt.lighter(tint, 1.2) : tint)

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: workRow
                anchors.centerIn: parent
                spacing: s.px(8)

                Shape {
                    id: spinner
                    readonly property real r: spinner.width * 0.4
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(10)
                    height: width
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: Qt.alpha(workPane.tint, 0.22)
                        strokeWidth: 1.5 * s.unit
                        fillColor: "transparent"
                        PathAngleArc {
                            centerX: spinner.width / 2
                            centerY: spinner.width / 2
                            radiusX: spinner.r
                            radiusY: spinner.r
                            startAngle: 0
                            sweepAngle: 360
                        }
                    }
                    ShapePath {
                        strokeColor: workPane.ink
                        strokeWidth: 1.5 * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: spinner.width / 2
                            centerY: spinner.width / 2
                            radiusX: spinner.r
                            radiusY: spinner.r
                            startAngle: s.arcAngle
                            sweepAngle: 110
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: workPane.text
                    color: s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
                }
            }
        }

        // Done: small check mark that draws itself.
        Item {
            id: donePane
            readonly property bool on: s.success
            property string text: ""
            Binding on text { when: donePane.on; value: s.label; restoreMode: Binding.RestoreNone }
            /// How much of the check has been drawn so far (0 to 1).
            property real draw: 1

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            onOnChanged: {
                if (on && s.live) {
                    drawIn.restart()
                } else if (on) {
                    draw = 1
                }
            }
            SequentialAnimation {
                id: drawIn
                PropertyAction { target: donePane; property: "draw"; value: 0 }
                PauseAnimation { duration: 60 }
                NumberAnimation { target: donePane; property: "draw"; to: 1; duration: s.motion.rise; easing.type: Easing.OutCubic }
            }

            Row {
                id: doneRow
                anchors.centerIn: parent
                spacing: s.px(7)

                // Shapes has no stroke "trim": the end walks along the path.
                // The drawing was made at 11 × 10; kx and ky take it to the
                // current full size.
                Shape {
                    id: check
                    readonly property real kx: check.width / 11
                    readonly property real ky: check.height / 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(11)
                    height: s.px(10)
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        id: tick
                        readonly property real l1: Math.hypot(3, 3)
                        readonly property real l2: Math.hypot(6, 6.4)
                        readonly property real run: donePane.draw * (l1 + l2)
                        readonly property real k1: Math.min(1, run / l1)
                        readonly property real k2: Math.max(0, (run - l1) / l2)
                        strokeColor: s.legible(s.dark ? Qt.lighter(s.tone, 1.25) : s.tone)
                        strokeWidth: 1.6 * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 1.2 * check.kx
                        startY: 5.2 * check.ky
                        PathLine { x: (1.2 + 3 * tick.k1) * check.kx; y: (5.2 + 3 * tick.k1) * check.ky }
                        PathLine { x: (4.2 + 6 * tick.k2) * check.kx; y: (8.2 - 6.4 * tick.k2) * check.ky }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: donePane.text
                    color: s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
                }
            }
        }

        // Error and notice: "!" or "i" in a thin ring + the message, which elides.
        Item {
            id: alertPane
            readonly property bool on: s.error || s.notice
            property string text: ""
            property bool isError: false
            property color tint: s.tone
            Binding on text { when: alertPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on isError { when: alertPane.on; value: s.error; restoreMode: Binding.RestoreNone }
            Binding on tint { when: alertPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: alertRow
                anchors.centerIn: parent
                spacing: s.px(7)

                // The sign is made of shapes, not of a font: exact, crisp
                // center at any size. The ring has an even side, so the
                // center falls between two pixels on both axes; the sign's
                // stroke stays fractional, like a glyph's (1.4 px in a ring
                // of 12 does not fit whole without fattening).
                Item {
                    id: sign
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.even(12)
                    height: width
                    readonly property real k: width / 12
                    readonly property color glyph: s.legible(s.dark ? Qt.lighter(alertPane.tint, 1.25) : alertPane.tint)
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: "transparent"
                        border.color: sign.glyph
                        border.width: 1.2 * s.unit
                    }
                    // A Shape, not a Rectangle: on the software renderer the
                    // Rectangle snaps to the pixel grid, and the dot stuck to the
                    // stem (the "i" became an "l").
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: sign.glyph
                            PathRectangle {
                                x: sign.width / 2 - 0.7 * sign.k
                                y: (alertPane.isError ? 2.4 : 5.2) * sign.k
                                width: 1.4 * sign.k
                                height: (alertPane.isError ? 4.4 : 4.2) * sign.k
                                radius: 0.7 * sign.k
                            }
                            PathRectangle {
                                x: sign.width / 2 - 0.7 * sign.k
                                y: (alertPane.isError ? 8.2 : 2.4) * sign.k
                                width: 1.4 * sign.k
                                height: 1.4 * sign.k
                                radius: 0.7 * sign.k
                            }
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: alertPane.text
                    color: alertPane.isError ? s.inkError : s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
                    // A long message elides: the pill stops at 320.
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, s.maxWidth - 2 * s.pad - sign.width - alertRow.spacing)
                }
            }
        }
    }
}
