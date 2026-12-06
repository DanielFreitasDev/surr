import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * The switch drawing: a track that lights up in the brand gradient and a
 * knob that slides with a slight "overshoot" and stretches while the finger
 * holds it. Visual only — the T.Switch that uses it decides.
 *
 * When off, the track has a 1 px outline at 3:1 (WCAG 1.4.11) and the knob a
 * thin line of the same color: in light, a white knob on a light track sat
 * at 1.45:1 and, in software (without the shadow), vanished. Chosen from
 * three drawings (build-design/f5/interruptor-alternativas.png); the dark
 * Material knob changed the control's look.
 */
Item {
    id: track

    property bool checked: false
    property bool down: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.3)
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.3)

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Brand.trackOff(track.dark)
        border.width: 1
        // When on, the gradient covers the track; the outline goes away with it,
        // otherwise its smoothed border would make a dark rim around the gradient.
        border.color: track.checked ? Qt.alpha(Brand.fieldBorder(track.dark), 0) : Brand.fieldBorder(track.dark)
        Behavior on border.color {
            ColorAnimation { duration: Kirigami.Units.longDuration }
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        opacity: track.checked ? 1 : 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Brand.accentFill(track.dark) }
            GradientStop { position: 1; color: Brand.orchid }
        }
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }

    Kirigami.ShadowedRectangle {
        id: knob
        readonly property real gap: 3
        height: track.height - gap * 2
        width: track.down ? height * 1.25 : height
        radius: height / 2
        y: gap
        x: track.checked ? track.width - width - gap : gap
        color: Brand.knob
        border.width: track.checked ? 0 : 1
        border.color: Brand.fieldBorder(track.dark)
        shadow.size: 6
        shadow.yOffset: 1
        shadow.color: Brand.knobShadow

        Behavior on x {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutBack
                easing.overshoot: 1.4
            }
        }
        Behavior on width {
            NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
        }
    }
}
