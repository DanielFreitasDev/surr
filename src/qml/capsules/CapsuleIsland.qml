import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Island: a deep, compact pill, like a cutout in the screen glass.
 * It has no fixed size: it stretches and shrinks according to what it has to
 * say, with a spring (a slight overshoot and the settling), and the content
 * swaps inside with a cross-fade.
 *
 *   preparing   ~150 × 38  dot that emits a "ping" + "Preparing…"
 *   recording    300 × 44  glowing dot · compact wave · time
 *   working      the text  arc that turns and breathes + "Transcribing…"
 *   done        ~170 × 40  check mark that draws itself + "Done"
 *   error/notice up to 460 "!" or "i" in a tinted seal + the message (elides)
 *
 * Dark: the usual black island, with the inner glass line (lighter at the top)
 * and the shadow in two tinted layers (CapsuleTokens.js). Light: "porcelain", a
 * slightly warm ivory-white island. The shine of the black glass becomes a
 * subtle enamel (lighter at the top, one tone below at the bottom) and the inner
 * line becomes a warm thread, firmer at the bottom: it is what separates the
 * island from a white wallpaper when there is no shadow (software). The ink is
 * the window text one, and the state tones are the window ones in the light
 * theme. The same spring in both themes.
 *
 * designWidth is the largest format; the body stays centered and animates its
 * own width. Every measurement goes through px(); the body heights are even, so
 * that centered content lands on the grid. Everything is shape and flat color
 * (no MultiEffect): it looks the same in the software renderer. The shadow
 * comes from the ShadowedRectangle (without a border, which it would paint over
 * the shadow); the inner line is a gradient ring drawn INSIDE the body, opaque
 * over opaque, without leaking the wallpaper.
 */
CapsuleStyle {
    id: s

    designWidth: 460
    designHeight: 48

    // ---- Measurements and colors --------------------------------------------
    readonly property int maxWidth: s.px(460)
    /// The body. Light: warm ivory (#faf9f6), not the violet-white of the
    /// Classic: the Island is an object, not a window surface.
    readonly property color bodyColor: s.dark ? "#050506" : "#faf9f6"
    // Dark 18.7:1 and 12.4:1 on the black; light 16.4:1 and 6.4:1 on the ivory.
    readonly property color ink: s.dark ? "#f5f5f7" : Tokens.ink(false)
    readonly property color inkSoft: s.dark ? "#c9c9d0" : Tokens.inkSoft(false)
    /// Error: dark 14.9:1; light 5.5:1.
    readonly property color inkError: s.dark ? "#ffd2ce" : Tokens.inkError(false)

    /// The format of each phase, in whole pixels. When hidden, the island
    /// retracts while it disappears.
    readonly property int targetWidth: Math.round(
        s.preparing ? Math.max(s.px(150), prepPane.implicitWidth + s.px(40))
        : s.recording ? s.px(300)
        : s.working ? Math.max(s.px(180), workPane.implicitWidth + s.px(44))
        : s.success ? Math.max(s.px(170), donePane.implicitWidth + s.px(48))
        : (s.error || s.notice) ? Math.min(s.maxWidth, Math.max(s.px(200), alertPane.implicitWidth + s.px(44)))
        : s.px(132))
    /// Even heights: the centered content is symmetric around the middle.
    readonly property int targetHeight: {
        if (s.preparing) return s.even(38)
        if (s.recording || s.error || s.notice) return s.even(44)
        if (s.working || s.success) return s.even(40)
        return s.even(34)
    }

    // ---- Time and smoothed level ------------------------------------------
    property real t: 0
    /// The level rises fast and falls slowly: the wave does not flicker between
    /// syllables.
    property real lv: 0
    /// "Working" arc: integrated angle (constant speed without jumps) and an
    /// opening that breathes.
    property real arcAngle: -90
    property real arcSweep: 220
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.35 : 0.08
            s.lv += (target - s.lv) * k
            if (s.working) {
                s.arcAngle = (s.arcAngle + frameTime * 320) % 360
                s.arcSweep = 70 + 170 * (0.5 - 0.5 * Math.cos(s.t * 3.1))
            }
        }
    }
    // Still (thumbnail): a nice, fixed instant of the wave.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3

    // ---- The island ---------------------------------------------------------
    Item {
        id: island
        anchors.centerIn: parent

        // Spring: with damping ~0.65 the shape overshoots the target by about 6
        // % and settles in ~0.4 s. The SpringAnimation keeps the velocity when
        // the target changes midway: a quick phase switch does not jolt. It is
        // the identity of the style ("stretches and shrinks"), so it stays
        // outside the common motion table (Tokens.motion). The spring does not
        // depend on the scale: the displacement grows with `unit`, the time is
        // the same.
        property real bodyWidth: s.targetWidth
        property real bodyHeight: s.targetHeight
        Behavior on bodyWidth { SpringAnimation { spring: 4.0; damping: 0.32; epsilon: 0.2 } }
        Behavior on bodyHeight { SpringAnimation { spring: 4.2; damping: 0.36; epsilon: 0.1 } }
        width: bodyWidth
        height: bodyHeight

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.86
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        transform: Translate { id: shake }
        // Error: a short "no", sideways.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -6 * s.unit; duration: 55; easing.type: Easing.OutQuad }
            NumberAnimation { target: shake; property: "x"; to: 5 * s.unit; duration: 75; easing.type: Easing.InOutQuad }
            NumberAnimation { target: shake; property: "x"; to: -2.5 * s.unit; duration: 75; easing.type: Easing.InOutQuad }
            NumberAnimation { target: shake; property: "x"; to: 0; duration: 90; easing.type: Easing.OutQuad }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Shadow in two layers, a single light, from above: two stacked opaque
        // bodies, the bottom one with the ambient (wide and soft), the top one
        // with the contact (short and firm). Before, it was a single black one
        // (16 + 3 px). The largest (5 + 16 px) fades out before the 24 px
        // slack: the tallest body (44) is 2 px from the capsule edge (48). It
        // only exists with a GPU.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: s.bodyColor
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: s.bodyColor
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }

        // Light: the porcelain enamel. A lighter tone at the top and one tone
        // below at the bottom (the light comes from above); in the dark theme
        // the black is flat.
        Shape {
            id: glaze
            anchors.fill: parent
            visible: !s.dark
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: glaze.height
                    GradientStop { position: 0; color: "#fefdfb" }
                    GradientStop { position: 0.55; color: "#faf9f6" }
                    GradientStop { position: 1; color: "#f3f1ec" }
                }
                PathRectangle { width: glaze.width; height: glaze.height; radius: glaze.height / 2 }
            }
        }

        // Inner line of 1 physical px (it does not scale: it is a thread).
        // Dark: white light, lighter at the top, which detaches the black from
        // the dark wallpaper without becoming an outline. Light: a dark-ivory
        // thread, firmer at the bottom (the porcelain's own shadow), which
        // separates the island from a white wallpaper.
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
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(1, 1, 1, 0.17) : Qt.rgba(0.29, 0.24, 0.18, 0.15) }
                    GradientStop { position: 0.5; color: s.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0.29, 0.24, 0.18, 0.17) }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0.29, 0.24, 0.18, 0.26) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }

        // ---- Content: one pane per phase, with cross-fade -------------------
        // Each pane freezes its own text when it leaves the scene: the label
        // changes together with the phase, and the pane that is disappearing
        // must not show the text of the one coming in.

        // Preparing: a dot that emits a "ping" (the microphone has not opened
        // yet; saying "recording" now would make the user speak into the void).
        Item {
            id: prepPane
            readonly property bool on: s.preparing
            property string text: ""
            Binding on text { when: prepPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.centerIn: parent
            implicitWidth: prepRow.implicitWidth
            implicitHeight: prepRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }

            Row {
                id: prepRow
                anchors.centerIn: parent
                spacing: s.px(9)

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(8)
                    height: width
                    Rectangle {
                        id: ping
                        anchors.centerIn: parent
                        width: parent.width
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.color: s.accent
                        border.width: 1.2 * s.unit
                        opacity: 0
                        ParallelAnimation {
                            running: s.preparing && s.animating
                            loops: Animation.Infinite
                            NumberAnimation { target: ping; property: "scale"; from: 1; to: 2.6; duration: 1000; easing.type: Easing.OutCubic }
                            NumberAnimation { target: ping; property: "opacity"; from: 0.8; to: 0; duration: 1000; easing.type: Easing.OutCubic }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: s.accent
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: prepPane.text
                    color: s.inkSoft
                    font.pixelSize: s.px(13)
                    font.weight: Font.Medium
                }
            }
        }

        // Recording: glowing dot on the left, wave in the middle, time on the
        // right.
        Item {
            id: recPane
            readonly property bool on: s.recording
            property string text: ""
            Binding on text { when: recPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.94
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }

            Item {
                id: recDot
                x: s.px(17)
                anchors.verticalCenter: parent.verticalCenter
                width: s.px(11)
                height: width

                // Glow: a gradient that reaches zero at the inscribed circle of
                // the square, so it never shows an edge; it grows with the
                // voice. In the light theme, weaker: light on porcelain turns
                // into a pinkish smudge.
                Shape {
                    id: glow
                    readonly property real d: s.px(34)
                    anchors.centerIn: parent
                    width: d
                    height: d
                    preferredRendererType: Shape.CurveRenderer
                    opacity: (s.dark ? 0.3 : 0.22) + s.shownLevel * (s.dark ? 0.7 : 0.45)
                    scale: 0.7 + s.shownLevel * 0.4
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: glow.d / 2
                            centerY: glow.d / 2
                            focalX: centerX
                            focalY: centerY
                            centerRadius: glow.d / 2
                            GradientStop { position: 0; color: Qt.alpha(s.accent, 0.6) }
                            GradientStop { position: 0.45; color: Qt.alpha(s.accent, 0.2) }
                            GradientStop { position: 1; color: Qt.alpha(s.accent, 0) }
                        }
                        PathRectangle { width: glow.d; height: glow.d }
                    }
                }
                // Core: a shape, not a Rectangle with a gradient (which the
                // software renderer draws octagonal at this size).
                Shape {
                    id: core
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: core.width * 0.36
                            centerY: core.width * 0.32
                            focalX: centerX
                            focalY: centerY
                            centerRadius: core.width * 0.82
                            GradientStop { position: 0; color: Qt.lighter(s.accent, 1.35) }
                            GradientStop { position: 1; color: s.accent }
                        }
                        PathRectangle { width: core.width; height: core.height; radius: core.width / 2 }
                    }
                }
            }

            // Compact wave: bars mirrored on the middle line, in the center, in
            // a strip of fixed, even height. Live, the height is continuous
            // (the wave moves every frame, and pixel steps would make it
            // jitter); still (thumbnail), each bar has an even height, on the
            // grid.
            Row {
                id: wave
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: -s.px(4)
                height: s.even(32)
                spacing: s.px(2)
                readonly property int count: 26

                Repeater {
                    model: wave.count
                    Rectangle {
                        required property int index
                        readonly property real u: index / (wave.count - 1)
                        /// Taller in the middle, like a voice.
                        readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.06 + 0.88 * u)), 1.3)
                        // Wide waves and a thin one, for texture: it reads as a
                        // voice.
                        readonly property real speech: {
                            const tt = s.shownTime
                            const a = Math.sin(tt * 6.4 - index * 0.42)
                            const b = Math.sin(tt * 2.9 + index * 0.27)
                            const c = Math.sin(tt * 12.1 - index * 0.77)
                            return 0.55 + 0.26 * a + 0.14 * b + 0.07 * c
                        }
                        readonly property real exact: 3 + s.shownLevel * 28 * envelope * speech

                        anchors.verticalCenter: parent.verticalCenter
                        width: s.px(3)
                        radius: width / 2
                        height: s.live ? exact * s.unit : s.even(exact)
                        // Dark: the core of the wave lightens, the user's color
                        // with light. Light: lightening on the ivory would
                        // erase the wave (below 3:1); the core stays in the
                        // full color and the ends fade through opacity.
                        color: s.dark ? Styles.mix(s.accent, "#ffffff", 0.12 + 0.3 * envelope) : s.accent
                        opacity: 0.55 + 0.45 * envelope
                    }
                }
            }

            Text {
                anchors.right: parent.right
                anchors.rightMargin: s.px(18)
                anchors.verticalCenter: parent.verticalCenter
                text: recPane.text
                color: s.ink
                font.pixelSize: s.px(14)
                font.weight: Font.DemiBold
                // Equal-width digits: the time does not jitter every tenth.
                font.features: { "tnum": 1 }
            }
        }

        // Working: an arc that turns and opens/closes, in the working color.
        Item {
            id: workPane
            readonly property bool on: s.working
            property string text: ""
            property color tint: s.tone
            Binding on text { when: workPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on tint { when: workPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.centerIn: parent
            implicitWidth: workRow.implicitWidth
            implicitHeight: workRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }

            Row {
                id: workRow
                anchors.centerIn: parent
                spacing: s.px(10)

                Shape {
                    id: spinner
                    readonly property real r: spinner.width / 2 - 1.5 * s.unit
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(16)
                    height: width
                    preferredRendererType: Shape.CurveRenderer
                    // Dimmed track: the arc runs over a path.
                    ShapePath {
                        strokeColor: Qt.alpha(workPane.tint, s.dark ? 0.2 : 0.18)
                        strokeWidth: 2 * s.unit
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
                    // Light: the full tone (it already reads on the ivory);
                    // lightening it would erase it.
                    ShapePath {
                        strokeColor: s.dark ? Qt.lighter(workPane.tint, 1.15) : workPane.tint
                        strokeWidth: 2 * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: spinner.width / 2
                            centerY: spinner.width / 2
                            radiusX: spinner.r
                            radiusY: spinner.r
                            startAngle: s.arcAngle
                            sweepAngle: s.arcSweep
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: workPane.text
                    color: s.ink
                    font.pixelSize: s.px(13)
                    font.weight: Font.Medium
                }
            }
        }

        // Done: the check mark draws itself inside a green circle that pops.
        Item {
            id: donePane
            readonly property bool on: s.success
            property string text: ""
            Binding on text { when: donePane.on; value: s.label; restoreMode: Binding.RestoreNone }
            /// How much of the check mark has been drawn (0 to 1).
            property real draw: 1

            anchors.centerIn: parent
            implicitWidth: doneRow.implicitWidth
            implicitHeight: doneRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }

            onOnChanged: {
                if (on && s.live) {
                    doneIn.restart()
                } else if (on) {
                    draw = 1
                    badge.scale = 1
                }
            }
            // The seal lands like every capsule seal (pop), and the check mark
            // draws itself right after.
            SequentialAnimation {
                id: doneIn
                ScriptAction { script: { donePane.draw = 0; badge.scale = 0.4 } }
                NumberAnimation {
                    target: badge; property: "scale"; to: 1; duration: s.motion.pop
                    easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot
                }
                NumberAnimation { target: donePane; property: "draw"; to: 1; duration: s.motion.rise; easing.type: Easing.OutCubic }
            }

            Row {
                id: doneRow
                anchors.centerIn: parent
                spacing: s.px(9)

                Shape {
                    id: badge
                    /// The check mark drawing was made on a 20 seal: k takes
                    /// the coordinates to the current size.
                    readonly property real k: badge.width / 20
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.even(20)
                    height: width
                    preferredRendererType: Shape.CurveRenderer
                    // Dark: the usual green. Light: the window's "done" tone
                    // (the light green vanishes on the ivory), on a light
                    // background.
                    ShapePath {
                        strokeColor: "transparent"
                        fillColor: s.dark ? Qt.alpha("#4cd07d", 0.22) : Qt.alpha(s.tone, 0.14)
                        PathRectangle { width: badge.width; height: badge.height; radius: badge.width / 2 }
                    }
                    // The check mark in two strokes; the end moves along the
                    // path according to `draw` (Shapes has no stroke "trim").
                    ShapePath {
                        id: tick
                        readonly property real l1: Math.hypot(3.2, 3.2)
                        readonly property real l2: Math.hypot(5.6, 6.2)
                        readonly property real run: donePane.draw * (l1 + l2)
                        readonly property real k1: Math.min(1, run / l1)
                        readonly property real k2: Math.max(0, (run - l1) / l2)
                        strokeColor: s.dark ? "#5ee08f" : s.tone
                        strokeWidth: 2.2 * badge.k
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 5.8 * badge.k
                        startY: 10.4 * badge.k
                        PathLine { x: (5.8 + 3.2 * tick.k1) * badge.k; y: (10.4 + 3.2 * tick.k1) * badge.k }
                        PathLine { x: (9 + 5.6 * tick.k2) * badge.k; y: (13.6 - 6.2 * tick.k2) * badge.k }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: donePane.text
                    color: s.ink
                    font.pixelSize: s.px(13)
                    font.weight: Font.DemiBold
                }
            }
        }

        // Error and notice: a tinted seal with "!" or "i" and the message,
        // which elides.
        Item {
            id: alertPane
            readonly property bool on: s.error || s.notice
            property string text: ""
            property bool isError: false
            property color tint: s.tone
            Binding on text { when: alertPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on isError { when: alertPane.on; value: s.error; restoreMode: Binding.RestoreNone }
            Binding on tint { when: alertPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.centerIn: parent
            implicitWidth: alertRow.implicitWidth
            implicitHeight: alertRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }

            Row {
                id: alertRow
                anchors.centerIn: parent
                spacing: s.px(10)

                // The sign is drawn with shapes, not a font: it stays at the
                // exact center of the seal and sharp at any size. Seal with an
                // even side and a 2 px stem: the stem lands entirely on the
                // grid.
                Item {
                    id: sign
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.even(20)
                    height: width
                    // Dark: the lightened tone on the black. Light: the full
                    // tone (4.4 to 4.6:1 on the seal on the ivory).
                    readonly property color glyph: s.dark ? Qt.lighter(alertPane.tint, alertPane.isError ? 1.3 : 1.2)
                                                          : alertPane.tint
                    /// The measurements of the sign, in whole pixels, from the
                    /// drawing on a 20 seal ("!": stem 4.6–11.4 and dot 13.2;
                    /// "i": dot 4.4 and stem 8.6–15.4). Stem and dot never
                    /// touch: the "i" does not turn into an "l" in the Small
                    /// size.
                    readonly property real k: width / 20
                    readonly property int stroke: 2
                    readonly property int cx: (width - stroke) / 2
                    readonly property int bangTop: Math.round(4.6 * k)
                    readonly property int bangBottom: Math.round(11.4 * k)
                    readonly property int bangDot: Math.max(Math.round(13.2 * k), bangBottom + 1)
                    readonly property int iDot: Math.round(4.4 * k)
                    readonly property int iTop: Math.max(Math.round(8.6 * k), iDot + stroke + 1)
                    readonly property int iBottom: Math.round(15.4 * k)
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: Qt.alpha(alertPane.tint, s.dark ? 0.24 : 0.14)
                            PathRectangle { width: sign.width; height: sign.height; radius: sign.width / 2 }
                        }
                    }
                    // "!": stem on top, dot below; "i": the opposite.
                    // A shape, not a Rectangle: in the software renderer the
                    // Rectangle snaps to the pixel grid and loses the drawing.
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: sign.glyph
                            PathRectangle {
                                x: sign.cx
                                y: alertPane.isError ? sign.bangTop : sign.iTop
                                width: sign.stroke
                                height: alertPane.isError ? sign.bangBottom - sign.bangTop : sign.iBottom - sign.iTop
                                radius: sign.stroke / 2
                            }
                            PathRectangle {
                                x: sign.cx
                                y: alertPane.isError ? sign.bangDot : sign.iDot
                                width: sign.stroke
                                height: sign.stroke
                                radius: sign.stroke / 2
                            }
                        }
                    }
                }
                Text {
                    id: alertText
                    anchors.verticalCenter: parent.verticalCenter
                    text: alertPane.text
                    color: alertPane.isError ? s.inkError : s.ink
                    font.pixelSize: s.px(13)
                    font.weight: Font.Medium
                    // A long message elides: the island stops at 460 and the
                    // text fits in what is left (margins and seal).
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, s.maxWidth - s.px(44) - sign.width - alertRow.spacing)
                }
            }
        }
    }
}
