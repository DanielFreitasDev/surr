import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * O texto de uma linha: ícone opcional num quadradinho tingido, o título e a
 * descrição logo abaixo. A descrição fica sempre à vista: dica escondida em
 * tooltip some justamente para quem mais precisa dela.
 */
RowLayout {
    id: rowText

    property string title
    property string description
    property string iconName
    property color tint: Brand.accent(dark)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    spacing: Kirigami.Units.largeSpacing

    Rectangle {
        visible: rowText.iconName !== ""
        Layout.alignment: Qt.AlignTop
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.9)
        implicitHeight: implicitWidth
        radius: Brand.radiusSmall + 2
        color: Qt.alpha(rowText.tint, rowText.dark ? 0.16 : 0.11)

        Kirigami.Icon {
            anchors.centerIn: parent
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            source: rowText.iconName
            color: rowText.tint
            isMask: true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: Math.round(Kirigami.Units.smallSpacing / 2)

        QQC2.Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: rowText.title
            color: Brand.text(rowText.dark)
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        QQC2.Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: rowText.description
            color: Brand.text2(rowText.dark)
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            lineHeight: 1.15
        }
    }
}
