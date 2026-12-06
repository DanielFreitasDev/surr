import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * The "−" and the "+" of the Stepper, drawn with two strokes (sharp at any
 * scale, without depending on the icon theme).
 */
Item {
    id: button

    property bool plus: true
    property bool pressed: false
    property bool hovered: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    implicitWidth: Math.round(Kirigami.Units.gridUnit * 2)
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.05)
    opacity: enabled ? 1 : 0.35

    Rectangle {
        anchors.centerIn: parent
        width: Math.round(Kirigami.Units.gridUnit * 1.45)
        height: width
        radius: width / 2
        color: button.pressed ? Brand.accentSoft(button.dark) : Brand.hover(button.dark)
        opacity: button.hovered || button.pressed ? 1 : 0
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.shortDuration }
        }
    }
    Rectangle {
        anchors.centerIn: parent
        width: Math.round(Kirigami.Units.gridUnit * 0.6)
        height: 2
        radius: 1
        color: button.hovered ? Brand.accent(button.dark) : Brand.text2(button.dark)
    }
    Rectangle {
        anchors.centerIn: parent
        visible: button.plus
        width: 2
        height: Math.round(Kirigami.Units.gridUnit * 0.6)
        radius: 1
        color: button.hovered ? Brand.accent(button.dark) : Brand.text2(button.dark)
    }
}
