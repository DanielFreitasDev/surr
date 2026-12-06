import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Settings row: title and description on the left and the control on the
 * right (`trailing`, the default content), or below, at full width (`below`),
 * for fields, lists and segmented controls. A fully clickable row is
 * SwitchRow (switch) or ActionRow (action).
 */
Item {
    id: row

    property string title
    property string description
    property string iconName
    property color tint: Brand.accent(dark)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    default property alias trailing: trailingRow.data
    property alias below: belowColumn.data

    readonly property real padH: Kirigami.Units.gridUnit
    readonly property real padV: Math.round(Kirigami.Units.gridUnit * 0.75)

    Layout.fillWidth: true
    implicitWidth: content.implicitWidth + padH * 2
    implicitHeight: content.implicitHeight + padV * 2
    opacity: enabled ? 1 : 0.5

    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    RowDivider { row: row }

    ColumnLayout {
        id: content
        x: row.padH
        y: row.padV
        width: row.width - row.padH * 2
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            Layout.fillWidth: true
            visible: rowText.visible || trailingRow.children.length > 0
            spacing: Kirigami.Units.largeSpacing

            RowText {
                id: rowText
                Layout.fillWidth: true
                visible: row.title !== "" || row.description !== "" || row.iconName !== ""
                title: row.title
                description: row.description
                iconName: row.iconName
                tint: row.tint
                dark: row.dark
            }
            RowLayout {
                id: trailingRow
                Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
                spacing: Kirigami.Units.smallSpacing
            }
        }
        ColumnLayout {
            id: belowColumn
            Layout.fillWidth: true
            visible: children.length > 0
            spacing: Kirigami.Units.smallSpacing
        }
    }
}
