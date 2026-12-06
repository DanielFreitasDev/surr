import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Terminal: a piece of a green phosphor monitor. A greenish-black rectangle
 * with slightly rounded corners, a thin border in the capsule's color,
 * typewriter lettering and a blinking block cursor at the end of the line.
 *
 * Each phase is a console line, in the style of the Linux boot:
 *   INIT mic |              preparing (the character spins)
 *   ● REC 00:03.2 ▂▅▇█▆▃…   recording, with a level meter in cells
 *   / transcribing...       working (it spins, and the ellipsis walks)
 *   [ OK ] Done             [ERROR] message           [NOTICE] message
 *
 * The CRT is suggested, never at the expense of reading: scan lines every
 * 3 px at 6 % alpha, a flash in the center of the glass, a phosphor glow made
 * of copies of the text shifted 1 px at low alpha (no MultiEffect or layer:
 * the text stays vector and crisp at the Large size) and the old television's
 * power-on, which opens from a line to the whole frame.
 *
 * Dark: the usual CRT. Light: the "LCD" rereading, a reflective liquid
 * crystal panel (pale grayish green) with ink in dark green, the same
 * lettering, the same blinking cursor and the same "power-on". An LCD does
 * not emit light: in the light theme there is no aura, flash or phosphor
 * halo, only a subtle inner shadow at the top of the glass (the panel sits
 * slightly inside the frame) and the lines, now the rows of pixels of the
 * crystal. The state colors are the window's (s.tone), as in an ANSI
 * terminal: done in aqua green, error in red, notice in amber, working in blue.
 *
 * Pixel grid: every measurement goes through px(); the meter's cells light up
 * at whole heights, and the scan lines are hairlines of 1 physical px.
 *
 * Everything works on the software renderer: only Text, Rectangle, Shapes and
 * the ShadowedRectangle.
 */
CapsuleStyle {
    id: s

    designWidth: 360
    designHeight: 56

    // ---- Palette ----------------------------------------------------------
    /// The screen background: the CRT's greenish black, or the LCD's crystal
    /// (#e2e8d8, pale grayish green: 1.25:1 against white, so the frame and
    /// the shadow are what separate it from a light wallpaper).
    readonly property color screen: s.dark ? "#07100a" : "#e2e8d8"
    /// The CRT glass lets 6 % of the wallpaper through; the LCD is opaque.
    readonly property color glassColor: s.dark ? Qt.rgba(0.027, 0.063, 0.039, 0.94) : s.screen
    /// The worst text background: the scan row over the worst glass. The
    /// line passes every 3 px behind the letters: on the CRT it lights up 6 %
    /// (over the glass composited on a white wallpaper, #161e19), on the LCD it
    /// darkens 4 %. The computation uses the strongest ink the line can have
    /// (white on the CRT, black on the LCD), which no phase reaches. Measured in
    /// tools/capsulas/tst_contraste.qml: with a smooth crystal, "[ERROR]" and
    /// "[ OK ]" were at 4.3:1 on the line's rows.
    readonly property color worstScreen: s.dark ? Styles.mix("#161e19", "#ffffff", 0.06)
                                                : Styles.mix(s.screen, "#000000", 0.04)
    /// The color that rules each phase (border, glow, tag and cursor): the state
    /// tone, at 4.5:1 over the screen (it is text: "REC", "[ OK ]"). The catalog's
    /// green comes out the same in the dark theme and #007726 on the LCD.
    readonly property color lineColor: s.atLeast(s.tone, s.worstScreen, 4.5)
    /// The plain text. Dark: the capsule's color lightened, like lit
    /// phosphor (pure, #33ff66, it dazzles in large blocks of text). Light: the
    /// same green, deeper than the tag, at 7:1 even on the line's row, like the
    /// crystal's dark segment.
    readonly property color phosphor: s.dark ? s.atLeast(Styles.mix(s.accent, "#ffffff", 0.32), s.worstScreen, 4.5)
                                             : s.atLeast(s.accent, s.worstScreen, 7.0)
    /// The LCD does not emit light: no glow around the text and the cells.
    readonly property bool glows: s.dark
    readonly property string monoFamily: "monospace"

    /// The color `c` with contrast `target` over `bg`: the same hue, the
    /// lightness moved only as much as needed, upward in the dark theme and
    /// downward in the light one (Tokens.legibleOn).
    function atLeast(c, bg, target) {
        return Tokens.legibleOn(c, bg, target, s.dark)
    }

    // ---- Clock --------------------------------------------------------------
    /// A tick every 90 ms moves everything that walks in steps (like a real
    /// terminal, nothing here glides): the spinning character, the ellipsis,
    /// the cursor and the REC dot. When still (thumbnail), the tick stays at 0:
    /// cursor lit, dot lit.
    property int tick: 0
    Timer {
        interval: 90
        repeat: true
        running: s.animating
        onTriggered: s.tick = (s.tick + 1) % 1200
    }
    /// The tick that counts: when still, always 0 (the clock keeps the last value
    /// of the animated preview, and the thumbnail would come out with the cursor off).
    readonly property int shownTick: s.live ? s.tick : 0
    readonly property var spinFrames: ["|", "/", "-", "\\"]
    readonly property string spin: spinFrames[s.shownTick % 4]
    /// Fixed-width ellipsis (monospaced): the cursor does not jump.
    readonly property string dots: ["   ", ".  ", ".. ", "..."][Math.floor(s.shownTick / 4) % 4]
    readonly property bool blinkOn: Math.floor(s.shownTick / 6) % 2 === 0

    /// "00:03.2", from `seconds` (the finished label comes as "3.2 s").
    function clock(sec) {
        const v = Math.max(0, sec)
        const m = Math.floor(v / 60)
        const r = v - m * 60
        const ss = Math.floor(r)
        const d = Math.floor((r - ss) * 10)
        return (m < 10 ? "0" : "") + m + ":" + (ss < 10 ? "0" : "") + ss + "." + d
    }

    readonly property string workName: s.work === "loading" ? KI18n.i18nc("@info:progress console line of the Terminal capsule, lowercase", "loading model")
                                      : (s.work === "refining" ? KI18n.i18nc("@info:progress console line of the Terminal capsule, lowercase", "refining")
                                                               : KI18n.i18nc("@info:progress console line of the Terminal capsule, lowercase", "transcribing"))

    // ---- Meter level ----------------------------------------------------
    property real t: 0
    property real lv: 0
    FrameAnimation {
        running: s.animating && s.recording
        onTriggered: {
            s.t += frameTime
            const k = s.level > s.lv ? 0.35 : 0.08
            s.lv += (s.level - s.lv) * k
        }
    }
    readonly property real shownLevel: s.live ? lv : (s.recording ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.6

    /*
     * A piece of text with a phosphor glow: four copies shifted 1 px, at low
     * alpha, underneath the crisp text. A component with no access to the
     * file's ids, so it receives everything through properties.
     */
    component Phosphor: Item {
        id: g
        property string text
        property color color
        property string family
        property bool bold: false
        property int pixelSize: 13
        /// Maximum width: past it, it elides.
        property real maxWidth: 10000
        /// Alpha of the glow copies; 0 on the LCD, which does not glow.
        property real glowAlpha: 0.16

        implicitWidth: Math.min(core.implicitWidth, maxWidth)
        implicitHeight: core.implicitHeight
        visible: text !== ""

        Repeater {
            model: [[-1, 0], [1, 0], [0, -1], [0, 1]]
            Text {
                required property var modelData
                visible: g.glowAlpha > 0
                x: modelData[0]
                y: modelData[1]
                width: g.width
                text: g.text
                color: Qt.alpha(g.color, g.glowAlpha)
                font: core.font
                elide: Text.ElideRight
            }
        }
        Text {
            id: core
            width: g.width
            text: g.text
            color: g.color
            font.family: g.family
            font.pixelSize: g.pixelSize
            font.weight: g.bold ? Font.Bold : Font.Medium
            elide: Text.ElideRight
        }
    }

    // ---- Body ---------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        // Old-television power-on: opens from a thin line to the frame.
        // It is the style's identity (the tube that turns on) and stays, in place
        // of the common "pop"; only the timings come from the table (the height
        // opens on "rise", the width ends on "pop", without overshooting).
        opacity: s.shown ? 1 : 0
        transform: Scale {
            origin.x: body.width / 2
            origin.y: body.height / 2
            xScale: s.shown ? 1 : 0.86
            yScale: s.shown ? 1 : 0.05
            Behavior on xScale { NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutCubic } }
            Behavior on yScale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

        // Phosphor glow leaking around the glass, in the phase's color. A gradient
        // on a square that reaches zero at the inscribed circle, flattened into the
        // ellipse: on a flattened shape it would end before reaching zero and the
        // edge would show as a straight line. It extends 18 px above and below,
        // within the 24 px margin. CRT only.
        Shape {
            id: aura
            readonly property real d: s.px(200)
            visible: s.glows
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: aura.d / 2
                    centerY: aura.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: aura.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.lineColor, 0.20) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.lineColor, 0.09) }
                    GradientStop { position: 1; color: Qt.alpha(s.lineColor, 0) }
                }
                PathRectangle { width: aura.d; height: aura.d }
            }
            transform: Scale {
                origin.x: aura.d / 2
                origin.y: aura.d / 2
                xScale: (body.width + s.px(56)) / aura.d
                yScale: (body.height + s.px(36)) / aura.d
            }
        }

        // Ambient shadow, in its own layer underneath, with a transparent body
        // (the CRT is translucent, and a second body would make it opaque). A
        // single light, from above, in the tokens' violet ink: it was flat black at 50 %.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: glass.radius
            color: "transparent"
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        // The glass, the frame and the contact shadow. The border comes opaque,
        // already mixed with the screen (the ShadowedRectangle paints it over the
        // shadow, and translucent it would let the background leak).
        Kirigami.ShadowedRectangle {
            id: glass
            anchors.fill: parent
            radius: s.px(8)
            color: s.glassColor
            border.width: 1
            border.color: Styles.mix(s.screen, s.lineColor, s.dark ? 0.35 : 0.42)
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
            Behavior on border.color { ColorAnimation { duration: s.motion.fade } }
        }

        // LCD: the crystal sits slightly inside the frame, and the frame casts
        // a short inner shadow at the top (light from above). The shape is the
        // whole glass, one pixel inside, and what stops is the gradient.
        Shape {
            anchors.fill: parent
            visible: !s.dark
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 1
                    x2: 0
                    y2: s.px(7)
                    GradientStop { position: 0; color: Qt.rgba(0.106, 0.200, 0.122, 0.13) }
                    GradientStop { position: 1; color: Qt.rgba(0.106, 0.200, 0.122, 0) }
                }
                PathRectangle {
                    x: 1
                    y: 1
                    width: body.width - 2
                    height: body.height - 2
                    radius: glass.radius - 1
                }
            }
        }

        // Flash in the center of the tube: the middle of the CRT is brighter than the corners.
        Shape {
            id: bloom
            readonly property real d: s.px(100)
            visible: s.glows
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: bloom.d / 2
                    centerY: bloom.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: bloom.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.lineColor, 0.09) }
                    GradientStop { position: 1; color: Qt.alpha(s.lineColor, 0) }
                }
                PathRectangle { width: bloom.d; height: bloom.d }
            }
            transform: Scale {
                origin.x: bloom.d / 2
                origin.y: bloom.d / 2
                xScale: (body.width - s.px(4)) / bloom.d
                yScale: (body.height - s.px(4)) / bloom.d
            }
        }

        // Scan lines (on the LCD, the crystal's rows of pixels): a hairline of
        // 1 physical px every 3 px, 6 % alpha (4 % on the LCD, where the ink is
        // dark and weighs more). Near the corners the stroke shrinks to follow
        // the rounding (a clip would be rectangular and the stroke would stick
        // out of the corner); the ends land on whole pixels.
        Repeater {
            id: scan
            readonly property int pitch: Math.max(2, s.px(3))
            // Before the layout the height is 0: the model must not go negative.
            model: Math.max(0, Math.floor((body.height - 4) / pitch))
            Rectangle {
                required property int index
                readonly property real cy: 2.5 + index * scan.pitch
                readonly property real edge: Math.min(cy, body.height - cy)
                readonly property real r: glass.radius
                readonly property real inset: Math.round(edge >= r ? 1.5 : 1.5 + r - Math.sqrt(r * r - (r - edge) * (r - edge)))
                x: inset
                y: cy - 0.5
                width: body.width - 2 * inset
                height: 1
                color: Qt.alpha(s.lineColor, s.dark ? 0.06 : 0.04)
            }
        }

        // ---- The console line -----------------------------------------------
        Row {
            id: line
            x: s.px(16)
            anchors.verticalCenter: parent.verticalCenter
            spacing: s.px(8)

            readonly property real room: body.width - s.px(32)

            // The REC dot (blinks in steps) or the spinning character.
            Phosphor {
                id: lead
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                pixelSize: s.px(13)
                glowAlpha: s.glows ? 0.16 : 0
                bold: true
                color: s.lineColor
                opacity: s.recording && !s.blinkOn ? 0.25 : 1
                text: s.recording ? "●" : (s.working ? s.spin : "")
            }
            Phosphor {
                id: tag
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                pixelSize: s.px(13)
                glowAlpha: s.glows ? 0.16 : 0
                bold: true
                color: s.lineColor
                text: s.preparing ? "INIT" : s.recording ? "REC" : s.success ? "[ OK ]"
                      : s.error ? KI18n.i18nc("@label console tag of the Terminal capsule, keep the brackets", "[ERROR]")
                      : s.notice ? KI18n.i18nc("@label console tag of the Terminal capsule, keep the brackets", "[NOTICE]") : ""
            }
            Phosphor {
                id: msg
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                pixelSize: s.px(13)
                glowAlpha: s.glows ? 0.16 : 0
                // Error and notice in the window's text tones (in the dark theme, the
                // light ones: #ffb4b4 and #ffe2a6 read at 10:1 on the CRT). On the LCD,
                // the window's red and amber were at 4.4 and 4.5:1 on the crystal's
                // line row: they darken only as much as needed.
                color: s.error ? s.atLeast(Tokens.inkError(s.dark), s.worstScreen, 4.5)
                               : (s.notice ? s.atLeast(Tokens.inkNotice(s.dark), s.worstScreen, 4.5) : s.phosphor)
                text: s.preparing ? KI18n.i18nc("@info:progress console line of the Terminal capsule, %1 is a spinning character", "mic %1", s.spin)
                      : s.recording ? s.clock(s.seconds)
                      : s.working ? s.workName + s.dots
                      : s.label
                // What is left of the line after the other pieces: a long
                // message elides, it never stretches the terminal.
                maxWidth: Math.max(s.px(40), line.room - (lead.visible ? lead.width + line.spacing : 0)
                                   - (tag.visible ? tag.width + line.spacing : 0)
                                   - (meter.visible ? meter.width + line.spacing : 0)
                                   - cursor.width - line.spacing)
            }

            // Meter in cells: 16 columns, each with 8 steps (like the blocks
            // ▁▂▃▄▅▆▇█), over a dimmed track.
            Row {
                id: meter
                anchors.verticalCenter: parent.verticalCenter
                visible: s.recording
                spacing: s.px(2)
                readonly property int cells: 16
                /// Even height: the cells align at the base, and the meter
                /// stays centered on the text line.
                readonly property int cellHeight: s.even(18)

                Repeater {
                    model: meter.cells
                    Item {
                        id: cell
                        required property int index
                        readonly property real u: index / (meter.cells - 1)
                        readonly property real envelope: 0.45 + 0.55 * Math.sin(Math.PI * (0.08 + 0.84 * u))
                        readonly property real speech: {
                            const tt = s.shownTime
                            return 0.55 + 0.25 * Math.sin(tt * 7.0 - index * 0.55)
                                    + 0.14 * Math.sin(tt * 3.1 + index * 0.33)
                                    + 0.06 * Math.sin(tt * 13.0 - index * 1.1)
                        }
                        /// Lit steps, from 1 to 8 (always one lit: the
                        /// meter never disappears, it only lowers).
                        readonly property int steps: Math.max(1, Math.min(8, Math.round(s.shownLevel * 13 * envelope * speech)))

                        /// The lit height, in whole pixels (they were steps of
                        /// 2.25 px, which fell between pixels).
                        readonly property int lit: Math.round(cell.steps * meter.cellHeight / 8)

                        width: s.px(6)
                        height: meter.cellHeight

                        // Dimmed track: on the LCD, the segment that did not light up.
                        Rectangle {
                            anchors.fill: parent
                            color: Qt.alpha(s.lineColor, 0.10)
                        }
                        // Halo of the lit cell (phosphor; the LCD does not glow).
                        Rectangle {
                            visible: s.glows
                            x: -s.px(1)
                            width: parent.width + 2 * s.px(1)
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: -s.px(1)
                            height: cell.lit + 2 * s.px(1)
                            color: Qt.alpha(s.lineColor, 0.16)
                        }
                        Rectangle {
                            width: parent.width
                            anchors.bottom: parent.bottom
                            height: cell.lit
                            color: s.lineColor
                        }
                    }
                }
            }

            // Block cursor: blinks in steps only while animating; still, lit.
            Rectangle {
                id: cursor
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: s.px(1)
                width: s.px(8)
                height: s.px(15)
                color: s.lineColor
                opacity: s.blinkOn ? 0.9 : 0
                Rectangle {
                    visible: s.glows
                    anchors.fill: parent
                    anchors.margins: -s.px(1)
                    z: -1
                    color: Qt.alpha(s.lineColor, 0.18)
                }
            }
        }
    }
}
