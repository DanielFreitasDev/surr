import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Row that is an action ("Change shortcut…", "Test with the clip…"): the
 * whole row is the button, with the arrow on the right saying that something
 * happens on click.
 */
T.AbstractButton {
    id: control

    property string description
    property string iconName
    property color tint: Brand.accent(dark)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    property bool showChevron: true
    property bool busy: false
    readonly property real edge: Kirigami.Units.gridUnit

    Layout.fillWidth: true
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5

    leftPadding: edge
    rightPadding: edge
    topPadding: Math.round(Kirigami.Units.gridUnit * 0.75)
    bottomPadding: topPadding

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding

    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    contentItem: RowLayout {
        spacing: Kirigami.Units.largeSpacing

        RowText {
            Layout.fillWidth: true
            title: control.text
            description: control.description
            iconName: control.iconName
            tint: control.tint
            dark: control.dark
        }
        Spinner {
            visible: control.busy
            running: visible
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            dark: control.dark
        }
        Kirigami.Icon {
            visible: control.showChevron && !control.busy
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            source: "go-next-symbolic"
            color: control.hovered ? Brand.accent(control.dark) : Brand.text3(control.dark)
            isMask: true
            transform: Translate { x: control.hovered ? 2 : 0 }
        }
    }

    background: Item {
        RowDivider { row: control }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            radius: Brand.radiusControl
            color: control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark)
            opacity: control.hovered || control.down ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        FocusRing {
            visible: control.visualFocus
            inset: 3
            dark: control.dark
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.description: description
}
