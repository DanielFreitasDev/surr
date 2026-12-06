import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Aurora: the face of surr. Glass, a gradient border that turns slowly, a glow
 * that breathes with the voice and 28 bars in a running wave, in the brand
 * colors (coral → orchid → turquoise).
 *
 * Dark: the usual dark glass. Light: frosted white glass with the same ring;
 * the colors of the ring, the wave and the orb go through the light capsule's
 * rule (CapsuleTokens.adapt: same hue, lightness until 3.2:1 over white),
 * otherwise the turquoise and the coral would vanish. The aura and the shadow
 * are lighter: in the light theme, a strong glow turns into a stain.
 *
 * With another chosen color, the gradient is born from it (lighter → it →
 * neighbor on the color wheel), so the user's choice rules the whole look.
 *
 * Everything is a shape and a gradient (QtQuick.Shapes): it looks the same on
 * the software renderer, with no MultiEffect. Measurements through px(); the
 * live bars have a continuous height (the wave runs on every frame, and pixel
 * steps would make it tremble), and when still (thumbnail, inactive window)
 * they sit on the grid.
 */
CapsuleStyle {
    id: s

    designWidth: 344
    designHeight: 60

    // ---- Palette ----------------------------------------------------------
    /// The brand color, in the theme (the choice arrives already adapted to the theme).
    readonly property bool brand: Qt.colorEqual(s.accent, Tokens.adapt(Styles.find("aurora").accent, s.dark))
    readonly property color c1: Tokens.adapt(brand ? "#ff7a8a" : Qt.lighter(s.accent, 1.45), s.dark)
    readonly property color c2: s.accent
    readonly property color c3: Tokens.adapt(brand ? "#2fd6c6" : Qt.hsla((s.accent.hslHue + 0.12) % 1, Math.min(1, s.accent.hslSaturation + 0.1), Math.min(0.72, s.accent.hslLightness + 0.06), 1), s.dark)
    /// Outside recording, the ring and the orb take the state's color.
    readonly property bool byTone: s.working || s.success || s.error || s.notice
    readonly property color ringA: byTone ? Tokens.adapt(Qt.lighter(s.tone, 1.3), s.dark) : c1
    readonly property color ringB: byTone ? s.tone : c2
    readonly property color ringC: byTone ? Qt.darker(s.tone, 1.25) : c3

    function waveColor(t) {
        return t < 0.5 ? Styles.mix(s.c1, s.c2, t * 2) : Styles.mix(s.c2, s.c3, (t - 0.5) * 2)
    }

    // ---- Time and smoothed level -------------------------------------------
    property real t: 0
    /// The level rises fast and falls slowly: the wave does not flicker between syllables.
    property real lv: 0
    /// Angle of the border gradient. It turns on a single clock, with the
    /// speed of the phase: changing the duration of a running animation would
    /// only take effect on the next lap.
    property real spin: 35
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.35 : 0.08
            s.lv += (target - s.lv) * k
            const speed = s.working ? 230 : (s.listening ? 80 + 160 * s.lv : 45)
            s.spin = (s.spin + frameTime * speed) % 360
        }
    }
    // Still (thumbnail): a pretty, fixed instant of the wave.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3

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

        // Error: a quick "no" shake, side to side.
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

        // Aura: a diffuse glow underneath, which breathes with the voice. The
        // gradient is drawn on a circle (it reaches zero exactly at its edge) and
        // the circle is flattened into the ellipse: on a flattened shape the
        // circular gradient would end before fading out, and the shape's edge
        // would show as a straight line.
        Shape {
            id: aura
            readonly property real d: s.px(200)
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: (s.dark ? 0.6 : 0.4) + s.shownLevel * (s.dark ? 0.4 : 0.3)
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: aura.d / 2
                    centerY: aura.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: aura.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.ringB, 0.5) }
                    GradientStop { position: 0.55; color: Qt.alpha(s.ringB, 0.22) }
                    GradientStop { position: 1; color: Qt.alpha(s.ringB, 0) }
                }
                PathRectangle { width: aura.d; height: aura.d }
            }
            transform: Scale {
                origin.x: aura.d / 2
                origin.y: aura.d / 2
                xScale: (body.width + s.px(90)) / aura.d
                yScale: (body.height + s.px(44)) / aura.d
            }
        }

        // Shadow in two layers, a single light from above, like the Classic's and
        // the Island's: the ambient (wide and light) and the contact (short and
        // firm), with the values and color from CapsuleTokens. Transparent
        // body: the pill lets a little of what is behind it through, and an
        // opaque body underneath would replace that background with its own
        // color. Before, a strip with a vertical-only gradient and straight
        // sides, which read as a slab under the pill (the 0.7 "fresh eyes"
        // review). It only exists with a GPU; in software, the border separates
        // the capsule from the wallpaper.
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

        // The glass.
        Shape {
            id: glass
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: glass.height
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(0.11, 0.09, 0.18, 0.94) : Qt.rgba(1, 1, 1, 0.95) }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(0.05, 0.05, 0.10, 0.95) : Qt.rgba(0.957, 0.949, 0.992, 0.96) }
                }
                PathRectangle { width: glass.width; height: glass.height; radius: glass.height / 2 }
            }
        }
        // Reflection from above: the glass catches light. The shape is the whole
        // pill (slightly inset) and what stops at the middle is the gradient: a
        // half-height rectangle would have its corner radius cut by half the
        // height (the PathRectangle clamps it) and would leak outside the pill's
        // curve, in a light wedge at the top corner.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height * 0.55
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.07 : 0.7) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle {
                    x: 1.5 * s.unit
                    y: 1.5 * s.unit
                    width: body.width - 3 * s.unit
                    height: body.height - 3 * s.unit
                    radius: (body.height - 3 * s.unit) / 2
                }
            }
        }

        // Gradient border that turns: the ring is the difference between two
        // rounded rectangles (even-odd rule).
        Shape {
            id: ring
            readonly property real w: 1.6 * s.unit
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillGradient: ConicalGradient {
                    centerX: ring.width / 2
                    centerY: ring.height / 2
                    angle: s.spin
                    GradientStop { position: 0; color: s.ringA }
                    GradientStop { position: 0.33; color: s.ringB }
                    GradientStop { position: 0.66; color: s.ringC }
                    GradientStop { position: 1; color: s.ringA }
                }
                PathRectangle { width: ring.width; height: ring.height; radius: ring.height / 2 }
                PathRectangle {
                    x: ring.w
                    y: ring.w
                    width: ring.width - 2 * ring.w
                    height: ring.height - 2 * ring.w
                    radius: (ring.height - 2 * ring.w) / 2
                }
            }
        }

        // ---- Content ------------------------------------------------------
        // Orb on the left: the state in a little ball.
        Item {
            id: orb
            x: s.px(18)
            anchors.verticalCenter: parent.verticalCenter
            width: s.px(24)
            height: width

            Shape {
                id: halo
                readonly property real d: s.px(44)
                anchors.centerIn: parent
                width: d
                height: d
                preferredRendererType: Shape.CurveRenderer
                opacity: s.listening ? 0.5 + s.shownLevel * 0.5 : 0.45
                scale: s.listening ? 0.85 + s.shownLevel * 0.35 : 0.8
                Behavior on scale { NumberAnimation { duration: 120 } }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: halo.d / 2
                        centerY: halo.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: halo.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.ringB, s.dark ? 0.55 : 0.4) }
                        GradientStop { position: 1; color: Qt.alpha(s.ringB, 0) }
                    }
                    PathRectangle { width: halo.d; height: halo.d; radius: halo.d / 2 }
                }
            }
            // Core: a shape, not a Rectangle with a gradient (which the software
            // renderer draws octagonal at this size).
            Shape {
                id: core
                readonly property real d: s.px(14)
                anchors.centerIn: parent
                width: d
                height: d
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: core.d * 0.36
                        centerY: core.d * 0.32
                        focalX: centerX
                        focalY: centerY
                        centerRadius: core.d * 0.79
                        GradientStop { position: 0; color: Qt.lighter(s.ringB, 1.45) }
                        GradientStop { position: 1; color: s.ringB }
                    }
                    PathRectangle { width: core.d; height: core.d; radius: core.d / 2 }
                }
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                scale: s.success || s.error || s.notice ? 1.45 : 1
                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -0.5 * s.unit
                    visible: s.success || s.error || s.notice
                    text: s.success ? "✓" : (s.error ? "!" : "i")
                    // In the dark theme the tone is light and white does not read
                    // (1.8:1 on the ready turquoise): the sign takes the ink that reads
                    // over the tone (in the light theme, white, except on the notice amber).
                    color: Tokens.onTone(s.dark, s.tone)
                    font.pixelSize: s.px(9)
                    font.bold: true
                }
            }
            // Preparing: an arc turns around the orb.
            Shape {
                id: arc
                readonly property real d: s.px(24)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.preparing || s.working
                preferredRendererType: Shape.CurveRenderer
                RotationAnimation on rotation {
                    running: (s.preparing || s.working) && s.animating
                    from: 0
                    to: 360
                    duration: 900
                    loops: Animation.Infinite
                }
                ShapePath {
                    strokeColor: s.ringA
                    strokeWidth: 1.8 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 1.5 * s.unit
                        radiusY: radiusX
                        startAngle: 0
                        sweepAngle: 240
                    }
                }
            }
        }

        // The wave: 28 bars mirrored around the middle line, following the
        // voice. Outside recording it retracts and disappears, and the text takes
        // its place (the orb and the ring tell what is happening).
        Row {
            id: wave
            x: s.px(54)
            anchors.verticalCenter: parent.verticalCenter
            height: s.even(34)
            spacing: s.px(3)
            readonly property int count: 28
            opacity: s.listening ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Repeater {
                model: wave.count
                Rectangle {
                    id: bar
                    required property int index
                    readonly property real u: index / (wave.count - 1)
                    /// Taller in the middle, like a voice.
                    readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.08 + 0.84 * u)), 1.4)
                    // Wide waves (similar neighbors) and a thin one, for
                    // texture: it reads as a voice, not as noise.
                    readonly property real speech: {
                        const tt = s.shownTime
                        const a = Math.sin(tt * 6.2 - index * 0.34)
                        const b = Math.sin(tt * 2.7 + index * 0.21)
                        const c = Math.sin(tt * 11.3 - index * 0.62)
                        return 0.55 + 0.26 * a + 0.15 * b + 0.06 * c
                    }
                    readonly property real exact: s.listening ? 3 + s.shownLevel * 30 * envelope * speech : 3

                    width: s.px(3)
                    radius: width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    height: s.live && s.listening ? exact * s.unit : s.even(exact)
                    color: s.waveColor(u)
                    opacity: 0.95
                    Behavior on height {
                        enabled: !s.live || !s.listening
                        NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic }
                    }
                }
            }
        }

        Text {
            id: caption
            anchors.verticalCenter: parent.verticalCenter
            x: s.listening ? wave.x + wave.width + s.px(14) : wave.x
            width: parent.width - x - s.px(22)
            Behavior on x { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
            text: s.label
            color: s.error ? (s.dark ? "#ffb9c4" : Tokens.inkError(false)) : (s.dark ? "#f4f1ff" : Tokens.ink(false))
            font.pixelSize: s.px(13)
            font.weight: Font.DemiBold
            // Digits of equal width: the time does not jitter every tenth.
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
