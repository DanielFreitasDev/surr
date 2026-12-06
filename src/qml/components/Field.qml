import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Single-line text field. Background one step below the card, border with
 * 3:1 contrast (WCAG 1.4.11) and, with focus, an accent border and a soft
 * halo around it — the active field is found at a glance.
 *
 * Inherits the style's QQC2.TextField (org.kde.desktop), swapping only the
 * drawing: from there come the right-click menu (Cut, Copy, Paste), the hint
 * text and the "undo" turned off in a password field (QTBUG-103934). A plain
 * T.TextField lost all three — "paste the key here" with no Paste in the menu.
 */
QQC2.TextField {
    id: control

    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    /// Space reserved for an icon on the left (search) or buttons on the right.
    property real leadingSpace: 0
    property real trailingSpace: 0

    Layout.fillWidth: true

    padding: Math.round(Kirigami.Units.gridUnit * 0.45)
    leftPadding: Math.round(Kirigami.Units.gridUnit * 0.7) + leadingSpace
    rightPadding: Math.round(Kirigami.Units.gridUnit * 0.7) + trailingSpace
    hoverEnabled: true
    selectByMouse: true
    color: Brand.text(dark)
    selectionColor: Brand.accentFill(dark)
    selectedTextColor: Brand.onAccent
    placeholderTextColor: Brand.text3(dark)
    verticalAlignment: TextInput.AlignVCenter
    opacity: enabled ? 1 : 0.5

    background: Item {
        implicitWidth: Kirigami.Units.gridUnit * 10
        implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.05)

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: Brand.radiusControl + 3
            color: "transparent"
            border.width: 3
            border.color: Brand.accentSoft(control.dark)
            opacity: control.activeFocus ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            color: Brand.inset(control.dark)
            border.width: 1
            border.color: control.activeFocus ? Brand.accent(control.dark)
                        : control.hovered ? Brand.fieldBorderHover(control.dark)
                        : Brand.fieldBorder(control.dark)
            Behavior on border.color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
    }
}
