import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "Brand.js" as Brand

/*
 * Search: magnifier on the left, clear on the right when there is text, and
 * Ctrl+F moves focus to it (like the Kirigami.SearchField it replaces).
 */
Field {
    id: control

    leadingSpace: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
    trailingSpace: clear.visible ? clear.width : 0
    inputMethodHints: Qt.ImhNoPredictiveText

    Kirigami.Icon {
        anchors.left: parent.left
        anchors.leftMargin: Math.round(Kirigami.Units.gridUnit * 0.7)
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: Kirigami.Units.iconSizes.small
        implicitHeight: Kirigami.Units.iconSizes.small
        source: "search-symbolic"
        color: control.activeFocus ? Brand.accent(control.dark) : Brand.text3(control.dark)
        isMask: true
    }
    IconButton {
        id: clear
        anchors.right: parent.right
        anchors.rightMargin: Math.round(Kirigami.Units.smallSpacing / 2)
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.6)
        visible: control.length > 0
        icon.name: "edit-clear-symbolic"
        tip: KI18n.i18n("Clear the search")
        dark: control.dark
        onClicked: {
            control.clear()
            control.forceActiveFocus()
        }
    }
    // `sequences`, not `sequence`: outside the KDE theme (the CI container),
    // the default "Find" key has more than one combination, and `sequence`
    // binds only one and warns in the log.
    Shortcut {
        sequences: [StandardKey.Find]
        onActivated: control.forceActiveFocus()
    }
}
