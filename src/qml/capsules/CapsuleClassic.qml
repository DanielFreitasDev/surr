import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * Classic: the capsule as it has always been (the only one until 0.3.1) and
 * the default. Solid pill, a pulsing dot, 18 level bars and little dots while
 * it works.
 *
 * Dark: the measurements, colors and timings of the old capsule, with the
 * shadow in two tinted layers (contact and ambient, CapsuleTokens.js) and a
 * highlight line along the top, inside the border: it is what says "this
 * floats" in the dark, where the shadow barely shows. Light: the same nearly
 * white pill, a border that separates it from a white wallpaper even without a
 * shadow (software rendering), text in the window's text color and the chosen
 * color darkened until it reads on white.
 *
 * Pixel grid: every measurement goes through px(), and the bars have an even
 * height in a strip of fixed height; that way each bar is symmetric around
 * the middle line at any size (before, the finished capsule scaled up left
 * bars of 3, 2, 2, 2 px).
 *
 * The border is opaque, already mixed with the body: the ShadowedRectangle
 * paints the border over the shadow, and a translucent border would let the
 * wallpaper leak into a ring on the smoothed edge.
 */
CapsuleStyle {
    id: s

    designWidth: 324
    designHeight: 60

    Item {
        id: capsule
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.92
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Ambient shadow: wide and soft, drawn by an identical body underneath
        // (the one on top covers the middle). It only exists with a GPU.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: Tokens.body(s.dark)
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        // Body, border and the contact shadow (short, close).
        Kirigami.ShadowedRectangle {
            id: body
            anchors.fill: parent
            radius: height / 2
            color: Tokens.body(s.dark)
            border.color: Tokens.edge(s.dark)
            border.width: 1
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }
        // Highlight line along the top, inside the border (a 1 px ring that
        // fades out by half the height). In the light theme it is transparent.
        Shape {
            anchors.fill: parent
            visible: s.dark
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 1
                    x2: 0
                    y2: body.height / 2
                    GradientStop { position: 0; color: Tokens.sheen(s.dark) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
                PathRectangle { x: 2; y: 2; width: body.width - 4; height: body.height - 4; radius: (body.height - 4) / 2 }
            }
        }

        Row {
            anchors.centerIn: parent
            spacing: s.px(12)

            // Recording dot: pulses while recording, stays still otherwise.
            Rectangle {
                id: dot
                anchors.verticalCenter: parent.verticalCenter
                width: s.px(11)
                height: width
                radius: width / 2
                color: s.tone

                SequentialAnimation on opacity {
                    running: s.listening && s.animating
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.35; duration: 620; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1.0; duration: 620; easing.type: Easing.InOutSine }
                }
                // When recording ends the animation stops wherever it is;
                // this returns the dot to full opacity for the next states.
                Connections {
                    target: s
                    function onListeningChanged() {
                        if (!s.listening) {
                            dot.opacity = 1
                        }
                    }
                }

                // "Preparing" looks different from "recording": the device takes
                // ~140 ms to deliver the first sample, and saying "recording"
                // before that would make the user speak into the void.
                Rectangle {
                    anchors.centerIn: parent
                    width: s.px(20)
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: s.tone
                    border.width: 1.5 * s.unit
                    visible: s.preparing
                    opacity: 0.5
                    RotationAnimation on rotation {
                        running: s.preparing && s.animating
                        loops: Animation.Infinite
                        from: 0
                        to: 360
                        duration: 1100
                    }
                }
            }

            // Level bars, fed by the real audio, in a strip of fixed height
            // (the strip does not change size with every level, so nothing
            // shifts by half a pixel).
            Row {
                anchors.verticalCenter: parent.verticalCenter
                height: s.even(30)
                spacing: s.px(3)
                visible: s.listening

                Repeater {
                    model: 18
                    Rectangle {
                        id: bar
                        required property int index
                        // Taller in the middle: the set looks like a wave.
                        readonly property real centre: 1.0 - Math.abs(index - 8.5) / 11.0
                        /// Target drawn at random on every step, while animating (at scale 1).
                        property real noisy: 4
                        /// Still (a gallery thumbnail): a fixed drawing of the level.
                        readonly property real still: 4 + s.level * 26 * centre * (0.72 + 0.28 * Math.abs(Math.sin(index * 1.7)))

                        width: s.px(3)
                        radius: width / 2
                        color: s.tone
                        opacity: s.dark ? 0.85 : 0.92
                        anchors.verticalCenter: parent.verticalCenter
                        height: s.even(s.animating ? noisy : still)

                        Behavior on height {
                            NumberAnimation { duration: s.motion.level; easing.type: Easing.OutQuad }
                        }

                        // Each bar has its own clock, shifted in time, so the
                        // set looks like a wave and not a block.
                        Timer {
                            interval: 55 + bar.index * 4
                            running: s.listening && s.animating
                            repeat: true
                            onTriggered: {
                                const noise = 0.65 + Math.random() * 0.35
                                bar.noisy = 4 + s.level * 26 * bar.centre * noise
                            }
                        }
                        onVisibleChanged: if (!visible) noisy = 4
                    }
                }
            }

            // The little "transcribing" dots.
            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: s.px(5)
                visible: s.working
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        width: s.px(6)
                        height: width
                        radius: width / 2
                        color: s.tone
                        anchors.verticalCenter: parent.verticalCenter
                        SequentialAnimation on opacity {
                            running: s.working && s.animating
                            loops: Animation.Infinite
                            PauseAnimation { duration: index * 150 }
                            NumberAnimation { to: 0.25; duration: 380 }
                            NumberAnimation { to: 1.0; duration: 380 }
                            PauseAnimation { duration: (2 - index) * 150 }
                        }
                    }
                }
            }

            // Neutral notice: an "i" in a circle, without the error color.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: s.notice
                width: s.px(18)
                height: width
                radius: width / 2
                color: "transparent"
                border.color: s.tone
                border.width: 1.5 * s.unit
                Text {
                    anchors.centerIn: parent
                    text: "i"
                    color: s.tone
                    font.pixelSize: s.px(12)
                    font.bold: true
                }
            }

            // Completed mark.
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: s.success
                text: "✓"
                color: s.tone
                font.pixelSize: s.px(20)
                font.bold: true
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: s.label
                color: s.error ? Tokens.inkError(s.dark) : Tokens.ink(s.dark)
                font.pixelSize: s.px(13)
                font.family: "Noto Sans"
                // Digits of equal width: the time does not jitter every tenth.
                font.features: { "tnum": 1 }
                // An error message can be long; elide it instead of stretching the
                // capsule across the whole screen.
                elide: Text.ElideRight
                width: Math.min(implicitWidth, capsule.width - s.px(120))
            }
        }
    }
}
