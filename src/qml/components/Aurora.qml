import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * The background at the top of the page, in the spirit of the README banner:
 * three diffuse glows in the page colors and a thin grid that fades out
 * downward.
 *
 * The glows drift slowly only while the window has focus and Plasma
 * animations are on (`animated`): an animated background keeps the window
 * redrawing at 60 fps, and that is not worth it with the window forgotten
 * behind the others. Switching pages changes the colors with a long
 * transition (the color animates inside Glow).
 */
Item {
    id: aurora

    property var hue: Brand.hue(0)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    property bool animated: false

    readonly property real strength: dark ? 0.34 : 0.22

    clip: true

    Glow {
        id: glowA
        width: Kirigami.Units.gridUnit * 30
        height: width * 0.8
        x: aurora.width - width * 0.62 + driftA.dx
        y: -height * 0.5 + driftA.dy
        tint: aurora.hue[0]
        strength: aurora.strength
    }
    Glow {
        id: glowB
        width: Kirigami.Units.gridUnit * 26
        height: width * 0.75
        x: -width * 0.38 + driftB.dx
        y: -height * 0.42 + driftB.dy
        tint: aurora.hue[1]
        strength: aurora.strength * 0.85
    }
    Glow {
        width: Kirigami.Units.gridUnit * 18
        height: width * 0.7
        x: aurora.width * 0.42 + driftB.dy * 1.5
        y: -height * 0.35 + driftA.dx * 0.4
        tint: Brand.teal
        strength: aurora.strength * 0.45
    }

    // Slow drift: two points wandering on out-of-phase ellipses.
    QtObject {
        id: driftA
        property real dx: 0
        property real dy: 0
    }
    QtObject {
        id: driftB
        property real dx: 0
        property real dy: 0
    }
    ParallelAnimation {
        running: aurora.animated && aurora.visible
        loops: Animation.Infinite
        SequentialAnimation {
            NumberAnimation { target: driftA; property: "dx"; to: -Kirigami.Units.gridUnit * 3; duration: 9000; easing.type: Easing.InOutSine }
            NumberAnimation { target: driftA; property: "dx"; to: Kirigami.Units.gridUnit * 1.5; duration: 11000; easing.type: Easing.InOutSine }
            NumberAnimation { target: driftA; property: "dx"; to: 0; duration: 7000; easing.type: Easing.InOutSine }
        }
        SequentialAnimation {
            NumberAnimation { target: driftA; property: "dy"; to: Kirigami.Units.gridUnit * 1.5; duration: 12000; easing.type: Easing.InOutSine }
            NumberAnimation { target: driftA; property: "dy"; to: 0; duration: 15000; easing.type: Easing.InOutSine }
        }
        SequentialAnimation {
            NumberAnimation { target: driftB; property: "dx"; to: Kirigami.Units.gridUnit * 2.5; duration: 13000; easing.type: Easing.InOutSine }
            NumberAnimation { target: driftB; property: "dx"; to: 0; duration: 14000; easing.type: Easing.InOutSine }
        }
        SequentialAnimation {
            NumberAnimation { target: driftB; property: "dy"; to: -Kirigami.Units.gridUnit; duration: 8000; easing.type: Easing.InOutSine }
            NumberAnimation { target: driftB; property: "dy"; to: Kirigami.Units.gridUnit; duration: 10000; easing.type: Easing.InOutSine }
            NumberAnimation { target: driftB; property: "dy"; to: 0; duration: 9000; easing.type: Easing.InOutSine }
        }
    }

    // The banner's 32 px grid, almost invisible, fading out downward.
    Canvas {
        id: grid
        anchors.fill: parent
        opacity: aurora.dark ? 0.9 : 0.7
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: aurora
            function onDarkChanged() { grid.requestPaint() }
        }
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const line = aurora.dark ? "255,255,255" : "40,30,110"
            const fade = ctx.createLinearGradient(0, 0, 0, height)
            fade.addColorStop(0, "rgba(" + line + ",0.06)")
            fade.addColorStop(1, "rgba(" + line + ",0)")
            ctx.strokeStyle = fade
            ctx.lineWidth = 1
            ctx.beginPath()
            const step = 32
            for (let x = 0.5; x < width; x += step) {
                ctx.moveTo(x, 0)
                ctx.lineTo(x, height)
            }
            for (let y = 0.5; y < height; y += step) {
                ctx.moveTo(0, y)
                ctx.lineTo(width, y)
            }
            ctx.stroke()
        }
    }
}
