import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Orb: a sphere of light that breathes with the voice. The sphere (52 px) is
 * made of radial-gradient layers (an almost white core, the color, the rim
 * light and a specular highlight at the top left) with an inner swirl (two
 * conic gradients turning in opposite directions) and a halo that grows and
 * lights up with the microphone level. While recording, three particles orbit
 * on a tilted ellipse, passing behind and in front of the sphere, and a voice
 * ribbon runs in the pill next to the time.
 *
 * The caption lives in a pill on the right; the sphere overlaps its tip.
 * Outside recording the sphere takes the state color: working, the swirl speeds
 * up; done, green with a check mark; error, red with "!" and a short shake;
 * notice, amber with "i".
 *
 * Dark: the usual one, with the pill shadow in two tinted layers
 * (CapsuleTokens.js). Light: the sphere on an almost white pill. Diffuse light
 * on white turns into a smudge, so the halo gives way to a short colored shadow
 * below the sphere (the light comes from above), which lights up with the voice
 * the way the halo did; the sphere loses its rim light (a light outline would
 * vanish on the white) and deepens at the edge, so the silhouette reads on the
 * pill and on the wallpaper. The particles and the ribbon become solid color.
 * The color arrives adapted to the theme (≥ 3.2:1 on the body).
 *
 * Pixel grid: every measurement goes through px(); the sphere and the pill have
 * an even height and the same middle, rounded; whatever animates every frame
 * (orbit, ribbon, halo) stays continuous. Everything is shape and gradient
 * (QtQuick.Shapes) and the symbols are strokes, not font glyphs: it looks the
 * same in the software renderer, without MultiEffect.
 */
CapsuleStyle {
    id: s

    designWidth: 300
    designHeight: 76

    // ---- Palette ----------------------------------------------------------
    /// Outside recording, the sphere takes the state color. While recording,
    /// `tone` is already the capsule color; the transition between the two is
    /// smooth. Both arrive adapted to the theme.
    property color c: s.working || s.success || s.error || s.notice ? s.tone : s.accent
    Behavior on c { ColorAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    readonly property color cLight: Styles.mix(s.c, "#ffffff", s.dark ? 0.42 : 0.3)
    readonly property color cCore: Styles.mix(s.c, "#ffffff", 0.82)
    readonly property color cDeep: Styles.mix(s.c, "#0b0618", 0.58)
    /// Light: the sphere edge darkens a little (the brand violet ink, not
    /// black) instead of lighting up; this is what draws the silhouette on the
    /// white.
    readonly property color cRim: Styles.mix(s.c, "#1b1640", 0.28)
    /// The dark arms of the swirl.
    readonly property color swirlDeep: s.dark ? s.cDeep : s.cRim
    readonly property bool marked: s.success || s.error || s.notice

    // ---- Time and smoothed level ------------------------------------------
    property real t: 0
    /// The level rises fast and falls slowly: the sphere does not flicker
    /// between syllables.
    property real lv: 0
    /// Swirl angle, integrated frame by frame: the speed changes with the phase
    /// and with the voice, and changing the duration of a running animation
    /// would only take effect on the next lap.
    property real spin: 35
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.recording ? s.level : (s.preparing ? 0.1 : 0)
            const k = target > s.lv ? 0.3 : 0.07
            s.lv += (target - s.lv) * k
            const speed = s.working ? 420 : (s.preparing ? 170 : (s.recording ? 60 + 280 * s.lv : 35))
            s.spin = (s.spin + frameTime * speed) % 360
        }
    }
    // Still (gallery thumbnail): a nice, fixed instant.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3
    readonly property real shownSpin: s.live ? spin : 35

    /// Base brightness of the halo per phase; the voice level adds on top.
    property real stateGlow: s.listening ? 0.22 : (s.working ? 0.5 : (s.marked ? 0.75 : 0))
    Behavior on stateGlow { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    readonly property real glow: Math.min(1, s.stateGlow + 0.85 * s.shownLevel
                                          + (s.working ? 0.12 * Math.sin(s.shownTime * 5) : 0))

    // ---- Geometry ----------------------------------------------------------
    // The sphere and the pill have an even height and the same top, rounded
    // down: the two middles coincide and land on the grid at any size (the
    // Small capsule is 65 px tall, and height / 2 would land on 32.5).
    readonly property int sphereSize: s.even(52)
    readonly property int cx: s.px(12) + sphereSize / 2
    readonly property int cy: Math.floor((s.height - sphereSize) / 2) + sphereSize / 2

    // ---- Body ---------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        transform: Translate { id: shake }

        // Error: a short "no", sideways.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -5 * s.unit; duration: 50 }
            NumberAnimation { target: shake; property: "x"; to: 4 * s.unit; duration: 65 }
            NumberAnimation { target: shake; property: "x"; to: -2.5 * s.unit; duration: 65 }
            NumberAnimation { target: shake; property: "x"; to: 1 * s.unit; duration: 60 }
            NumberAnimation { target: shake; property: "x"; to: 0; duration: 70 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // ---- Caption pill --------------------------------------------------
        // It slides out from behind the sphere on entry. Shadow in two layers,
        // like the Classic one: the ambient one comes from an identical pill
        // underneath (the top one covers the middle), and only exists with a
        // GPU. The border arrives already blended with the body: the
        // ShadowedRectangle paints the border over the shadow, and a
        // translucent border would let the light wallpaper leak through in a
        // ring.
        Item {
            id: pill
            property real shift: s.shown ? 0 : -34 * s.unit
            Behavior on shift { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
            x: s.cx + shift
            y: s.cy - height / 2
            width: s.width - s.cx
            height: s.even(40)
            readonly property real radius: height / 2
            /// Dark: the usual dark glass (93 %); light: the body from the
            /// tokens.
            readonly property color fill: s.dark ? Qt.rgba(0.075, 0.063, 0.118, 0.93) : Tokens.body(false)
            opacity: s.shown ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Kirigami.ShadowedRectangle {
                anchors.fill: parent
                radius: pill.radius
                color: pill.fill
                shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
                shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
                shadow.color: Tokens.shadowColor(s.dark, "ambient")
            }
            Kirigami.ShadowedRectangle {
                anchors.fill: parent
                radius: pill.radius
                color: pill.fill
                border.color: s.dark ? Qt.rgba(0.17, 0.155, 0.235, 0.93) : Tokens.edge(false)
                border.width: 1
                shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
                shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
                shadow.color: Tokens.shadowColor(s.dark, "contact")
            }

            // Top reflection: the dark pill is glass, not a flat cutout. The
            // shape is the whole pill (1 px inward) and what stops at the
            // halfway point is the gradient: a half-height rectangle would have
            // its corner radius limited to half the height and would leak out
            // of the curve. In the light theme the shadow already says "this is
            // above".
            Shape {
                anchors.fill: parent
                visible: s.dark
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: pill.height * 0.5
                        GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.07) }
                        GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                    }
                    PathRectangle { x: 1; y: 1; width: pill.width - 2; height: pill.height - 2; radius: (pill.height - 2) / 2 }
                }
            }
        }

        // ---- Halo (dark) ------------------------------------------------------
        // Over the pill: the sphere light tints its tip, like real light. The
        // gradient is drawn in a square and reaches zero exactly at the
        // inscribed circle; the scale flattens it and grows it with the voice.
        // At most, the vertical radius is 60 px from the center (38 from the
        // capsule + 22 of slack), so it fades out before the window edge.
        Shape {
            id: halo
            readonly property real d: 120 * s.unit
            x: s.cx - d / 2
            y: s.cy - d / 2
            width: d
            height: d
            visible: s.dark
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.35 + 0.65 * s.glow
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: halo.d / 2
                    centerY: halo.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: halo.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0.8) }
                    GradientStop { position: 0.45; color: Qt.alpha(s.c, 0.62) }
                    GradientStop { position: 0.66; color: Qt.alpha(s.c, 0.26) }
                    GradientStop { position: 0.84; color: Qt.alpha(s.c, 0.07) }
                    GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                readonly property real k: 0.62 + 0.38 * s.glow
                xScale: k * 1.12
                yScale: k
            }
        }

        // ---- Colored shadow (light) -----------------------------------------
        // The sphere lights what is below it: a flattened ellipse of the color,
        // centered on the foot of the sphere: the top half is hidden behind it
        // and only the bottom half shows (light from above). It lights up and
        // widens with the voice, in place of the halo. The lowest point is 34
        // px below the middle (72 of 76): inside the capsule itself.
        Shape {
            id: glowShadow
            readonly property real d: s.sphereSize
            x: s.cx - d / 2
            y: s.cy + d * 0.5 - d / 2
            width: d
            height: d
            visible: !s.dark
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.5 + 0.5 * s.glow
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: glowShadow.d / 2
                    centerY: glowShadow.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: glowShadow.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0.62) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.c, 0.26) }
                    GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                }
                PathRectangle { width: glowShadow.d; height: glowShadow.d }
            }
            transform: Scale {
                origin.x: glowShadow.d / 2
                origin.y: glowShadow.d / 2
                xScale: 0.9 + 0.25 * s.glow
                yScale: 0.3
            }
        }

        // ---- Particles ------------------------------------------------------
        // Tilted elliptical orbit: on the lower half of the ellipse the
        // particle passes in front of the sphere (higher z); on the upper half,
        // behind it and dimmer. It gives depth without any 3D. In the light
        // theme, a pearl: border in the color (the white core would vanish on
        // the white) and a light center (a dot of just the color, in front of
        // the sphere, looked like a smudge on it).
        Repeater {
            model: 3
            Shape {
                id: mote
                required property int index
                readonly property real a: s.shownTime * (1.3 + 1.6 * s.shownLevel) + index * 2.094 + index * index * 0.3
                readonly property real rx: (37 + index * 3) * s.unit
                readonly property real ry: (10 + index * 2) * s.unit
                readonly property real tilt: -0.32
                readonly property real ox: Math.cos(a) * rx
                readonly property real oy: Math.sin(a) * ry
                readonly property bool front: Math.sin(a) > 0
                readonly property real d: 15 * s.unit
                x: s.cx + ox * Math.cos(tilt) - oy * Math.sin(tilt) - d / 2
                y: s.cy + ox * Math.sin(tilt) + oy * Math.cos(tilt) - d / 2
                z: front ? 3 : 1
                width: d
                height: d
                scale: front ? 1 : 0.7
                opacity: s.recording ? (front ? 1 : 0.45) : 0
                Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                visible: opacity > 0
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: mote.d / 2
                        centerY: mote.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: mote.d / 2
                        GradientStop { position: 0; color: s.dark ? "#ffffff" : Styles.mix(s.c, "#ffffff", 0.6) }
                        GradientStop { position: 0.22; color: s.dark ? Qt.alpha(s.cCore, 0.95) : s.c }
                        // In the dark theme this stop coincides with the next
                        // one: the usual gradient, unchanged.
                        GradientStop { position: s.dark ? 0.45 : 0.34; color: s.dark ? Qt.alpha(s.cLight, 0.35) : Qt.alpha(s.c, 0.5) }
                        GradientStop { position: 0.45; color: s.dark ? Qt.alpha(s.cLight, 0.35) : Qt.alpha(s.c, 0.08) }
                        GradientStop { position: 1; color: Qt.alpha(s.dark ? s.cLight : s.c, 0) }
                    }
                    PathRectangle { width: mote.d; height: mote.d; radius: mote.d / 2 }
                }
            }
        }

        // ---- The sphere -----------------------------------------------------
        Item {
            id: sphere
            readonly property real d: s.sphereSize
            x: s.cx - d / 2
            y: s.cy - d / 2
            z: 2
            width: d
            height: d

            /// Entry: it is born small and pops slightly (the "pop" from the
            /// table).
            property real pop: s.shown ? 1 : 0.35
            Behavior on pop {
                NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
            }
            /// Preparing: it breathes slowly, waiting for the first sample.
            readonly property real breath: s.preparing ? 0.5 + 0.5 * Math.sin(s.shownTime * 4.2) : 0
            scale: pop * ((s.preparing ? 0.9 : 1) + 0.08 * s.shownLevel + 0.03 * breath)

            // Base: the color with the focus shifted to the top left, where the
            // light comes from; at the bottom right it deepens and gives the
            // volume. In the light theme the center is less white (the sphere
            // is the color, not a light) and the edge darkens to cRim, which
            // reads on the white.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        focalX: sphere.d * 0.4
                        focalY: sphere.d * 0.36
                        centerRadius: sphere.d / 2
                        GradientStop { position: 0; color: s.dark ? s.cCore : Styles.mix(s.c, "#ffffff", 0.62) }
                        GradientStop { position: 0.3; color: s.cLight }
                        GradientStop { position: 0.7; color: s.c }
                        GradientStop { position: 1; color: s.dark ? s.cDeep : s.cRim }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Swirl: two conic gradients in opposite directions (light and dark
            // arms). Just one would look like a spinning pizza; two crossed
            // look like fluid. The center, where the arms converge, stays under
            // the core right below. In the light theme, lighter and with arms
            // in the edge color (not nearly black): on the white, the dark arm
            // weighed too much and the point where the arms converge showed.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                opacity: (s.marked ? 0.25 : (s.working ? 0.95 : 0.6)) * (s.dark ? 1 : 0.7)
                Behavior on opacity { NumberAnimation { duration: s.motion.morph } }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: ConicalGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        angle: s.shownSpin
                        GradientStop { position: 0; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 0.12; color: Qt.alpha(s.cCore, 0.4) }
                        GradientStop { position: 0.3; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 0.62; color: Qt.alpha(s.cCore, 0.32) }
                        GradientStop { position: 0.8; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: ConicalGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        angle: 140 - s.shownSpin * 0.62
                        GradientStop { position: 0; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 0.2; color: Qt.alpha(s.swirlDeep, 0.38) }
                        GradientStop { position: 0.36; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 0.55; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 0.72; color: Qt.alpha(s.swirlDeep, 0.3) }
                        GradientStop { position: 0.88; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 1; color: Qt.alpha(s.swirlDeep, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Core: an almost white light in the middle, which hides the
            // convergence of the conic gradients and lights up with the voice.
            // In the light theme, more restrained: a strong white center would
            // leave the sphere washed out on the white pill.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                opacity: (s.recording ? 0.55 + 0.45 * s.shownLevel : 0.9) * (s.dark ? 1 : 0.85)
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d * 0.47
                        focalX: centerX
                        focalY: centerY
                        centerRadius: sphere.d * 0.4
                        GradientStop { position: 0; color: Qt.alpha(s.cCore, 0.9) }
                        GradientStop { position: 0.45; color: Qt.alpha(s.cCore, 0.3) }
                        GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Rim light (fresnel), dark theme only: the sphere lights up at the
            // outline, which separates it from the dark wallpaper and from the
            // pill. In the light theme a light outline would erase the
            // silhouette.
            Shape {
                anchors.fill: parent
                visible: s.dark
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: sphere.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.cLight, 0) }
                        GradientStop { position: 0.76; color: Qt.alpha(s.cLight, 0) }
                        GradientStop { position: 0.93; color: Qt.alpha(s.cLight, 0.42) }
                        GradientStop { position: 1; color: Qt.alpha(s.cCore, 0.6) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Specular highlight at the top left: a tilted ellipse (the
            // flattened circle, for the same reason as the halo). In both
            // themes: it is the light from above hitting the sphere.
            Shape {
                id: spec
                readonly property real d: 18 * s.unit
                x: sphere.d * 0.33 - d / 2
                y: sphere.d * 0.27 - d / 2
                width: d
                height: d
                rotation: -38
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: spec.d / 2
                        centerY: spec.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: spec.d / 2
                        GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.92) }
                        GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.5) }
                        GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                    }
                    PathRectangle { width: spec.d; height: spec.d; radius: spec.d / 2 }
                }
                transform: Scale {
                    origin.x: spec.d / 2
                    origin.y: spec.d / 2
                    xScale: 1.3
                    yScale: 0.66
                }
            }

            // Preparing: a thin arc turns around it, waiting for the microphone
            // ("preparing" must not look like "recording"). The arc goes from
            // the pill to the wallpaper: in the light theme, the full color.
            Shape {
                id: arc
                readonly property int d: s.even(66)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.preparing
                rotation: s.shownSpin * 1.4
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: s.dark ? Qt.alpha(s.cLight, 0.85) : s.c
                    strokeWidth: 1.8 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 2 * s.unit
                        radiusY: radiusX
                        startAngle: 0
                        sweepAngle: 110
                    }
                }
                ShapePath {
                    strokeColor: Qt.alpha(s.dark ? s.cLight : s.c, s.dark ? 0.35 : 0.45)
                    strokeWidth: 1.4 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 2 * s.unit
                        radiusY: radiusX
                        startAngle: 180
                        sweepAngle: 60
                    }
                }
            }

            // Outcome symbol: strokes, not a font (sharp at any size and the
            // same on every machine), drawn on the 52 grid and scaled with the
            // sphere, with a 1 px line below (shadow or highlight, depending on
            // the theme) that gives the relief.
            Item {
                id: mark
                anchors.fill: parent
                readonly property real k: sphere.d / 52
                opacity: s.marked ? 1 : 0
                scale: s.marked ? 1 : 0.4
                Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                visible: opacity > 0

                function pt(x, y) {
                    return Qt.point(x * k, y * k)
                }

                Repeater {
                    model: 2
                    Shape {
                        id: glyph
                        required property int index
                        readonly property bool shade: index === 0
                        width: mark.width
                        height: mark.height
                        y: shade ? 1.2 * s.unit : 0
                        preferredRendererType: Shape.CurveRenderer
                        // The sign in the color that reads on the tone
                        // (Tokens.onTone): on the dark sphere (the light theme
                        // tones), white in relief with a dark shadow below; on
                        // the light sphere (the dark theme tones and the notice
                        // amber in the light theme) white does not read, so the
                        // sign is dark and engraved, with the light highlight
                        // below (the light comes from above in both).
                        readonly property color ink: shade ? (Tokens.signIsInk(s.dark, s.tone) ? Qt.alpha("#ffffff", 0.45) : Qt.alpha(s.cDeep, 0.7))
                                                           : Tokens.onTone(s.dark, s.tone)
                        // Check mark.
                        ShapePath {
                            strokeColor: s.success ? glyph.ink : "transparent"
                            strokeWidth: 3.6 * s.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin
                            PathPolyline { path: [mark.pt(17, 27), mark.pt(23.5, 33), mark.pt(35.5, 19.5)] }
                        }
                        // "!" for error, "i" for notice: stem and dot.
                        ShapePath {
                            strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                            strokeWidth: 3.6 * s.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            PathPolyline { path: s.notice ? [mark.pt(26, 24.5), mark.pt(26, 35)] : [mark.pt(26, 16), mark.pt(26, 28.5)] }
                        }
                        ShapePath {
                            strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                            strokeWidth: 4.4 * s.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            PathPolyline { path: s.notice ? [mark.pt(26, 17.4), mark.pt(26, 17.5)] : [mark.pt(26, 35.4), mark.pt(26, 35.5)] }
                        }
                    }
                }
            }
        }

        // ---- Caption ----------------------------------------------------------
        // While recording, the time takes a fixed width and the voice ribbon
        // comes after it: the start of the ribbon does not jump when the time
        // goes from 9.9 to 10.0 s.
        Text {
            id: caption
            readonly property real textLeft: pill.x + s.px(44)
            x: textLeft
            // Rounded: the text height can be odd, and half a pixel would blur
            // the letters.
            y: Math.round(s.cy - height / 2)
            z: 4
            width: s.recording ? s.px(52) : pill.x + pill.width - textLeft - s.px(18)
            opacity: pill.opacity
            text: s.label
            // Dark: the usual tones; light: the window texts (16.9:1 and 5.6:1
            // on the body).
            color: s.error ? (s.dark ? "#ffc4cd" : Tokens.inkError(false)) : (s.dark ? "#f4f1ff" : Tokens.ink(false))
            font.pixelSize: s.px(13)
            font.weight: Font.DemiBold
            // Equal-width digits: the time does not jitter every tenth.
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }

        // Voice ribbon: two mirrored strips stacked, fading out at the ends
        // through a horizontal gradient (they never end in a straight cut). In
        // the light theme, the outer strip is the full color, deepening at the
        // end, and the inner one a light highlight: the volume comes from the
        // color, not from brightness.
        Shape {
            id: ribbon
            readonly property int n: 36
            x: caption.textLeft + s.px(56)
            y: s.cy - height / 2
            z: 4
            width: pill.x + pill.width - x - s.px(18)
            height: s.even(30)
            opacity: s.recording ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
            visible: opacity > 0
            preferredRendererType: Shape.CurveRenderer

            function band(phase, gain) {
                const top = []
                const bottom = []
                const mid = ribbon.height / 2
                const tt = s.shownTime
                for (let i = 0; i < ribbon.n; ++i) {
                    const u = i / (ribbon.n - 1)
                    // Taller in the middle, like a voice; three sines give
                    // texture.
                    const env = Math.pow(Math.sin(Math.PI * u), 1.6)
                    const w = 0.55 + 0.25 * Math.sin(tt * 5.8 - u * 9 + phase)
                            + 0.14 * Math.sin(tt * 2.6 + u * 5.3 + phase * 2)
                            + 0.06 * Math.sin(tt * 10.7 - u * 17)
                    const a = (0.8 + env * gain * (1 + 15 * s.shownLevel * w)) * s.unit
                    const x = u * ribbon.width
                    top.push(Qt.point(x, mid - a))
                    bottom.unshift(Qt.point(x, mid + a))
                }
                return top.concat(bottom)
            }

            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: ribbon.width
                    y2: 0
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0) }
                    GradientStop { position: 0.25; color: Qt.alpha(s.c, s.dark ? 0.75 : 0.95) }
                    GradientStop { position: 0.75; color: s.dark ? Qt.alpha(s.cLight, 0.75) : Qt.alpha(s.cRim, 0.9) }
                    GradientStop { position: 1; color: Qt.alpha(s.dark ? s.cLight : s.cRim, 0) }
                }
                PathPolyline { path: ribbon.band(0, 1) }
            }
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: ribbon.width
                    y2: 0
                    GradientStop { position: 0; color: Qt.alpha(s.cCore, 0) }
                    GradientStop { position: 0.4; color: Qt.alpha(s.cCore, s.dark ? 0.55 : 0.6) }
                    GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                }
                PathPolyline { path: ribbon.band(2.1, 0.55) }
            }
        }
    }
}
