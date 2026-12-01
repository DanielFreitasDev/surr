import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Linha de configuração: título e descrição à esquerda e o controle à direita
 * (`trailing`, o conteúdo padrão), ou embaixo, na largura toda (`below`), para
 * campos, listas e controles segmentados. Linha clicável inteira é
 * SwitchRow (interruptor) ou ActionRow (ação).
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
