import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Icon-only button (favorite, show password, close notice). Round, with a
 * tooltip on mouse hover; the tooltip is also the name for the screen reader.
 */
T.Button {
    id: control

    property string tip
    property color tint: Brand.text2(dark)
    property color activeTint: Brand.accent(dark)
    property bool active: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.8)
    implicitHeight: implicitWidth
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    icon.width: Kirigami.Units.iconSizes.small
    icon.height: Kirigami.Units.iconSizes.small
    opacity: enabled ? 1 : 0.45
    scale: down ? 0.92 : 1

    Behavior on scale {
        NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
    }

    contentItem: Item {
        Kirigami.Icon {
            anchors.centerIn: parent
            implicitWidth: control.icon.width
            implicitHeight: control.icon.height
            source: control.icon.name
            color: control.active ? control.activeTint : (control.hovered ? Brand.text(control.dark) : control.tint)
            isMask: true
            Behavior on color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark)
            opacity: control.hovered || control.down ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        FocusRing {
            visible: control.visualFocus
            inset: 0
            baseRadius: control.width / 2
            dark: control.dark
        }
    }

    QQC2.ToolTip.text: tip
    QQC2.ToolTip.visible: hovered && tip !== ""
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    Accessible.name: tip
}
