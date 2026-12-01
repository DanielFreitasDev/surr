import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * O desenho do interruptor: trilho que acende no gradiente da marca e uma
 * bolinha que desliza com um leve "passar do ponto" e se estica enquanto o
 * dedo segura. Só visual — quem decide é o T.Switch que o usa.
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
        color: track.dark ? "#3a3852" : "#d6d3e4"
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
        color: "#ffffff"
        shadow.size: 6
        shadow.yOffset: 1
        shadow.color: Qt.rgba(0.08, 0.04, 0.2, 0.35)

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
