import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Estado vazio ou de erro de uma lista: o ícone num quadrado com o gradiente
 * da página e um brilho atrás, o título e uma frase dizendo o que fazer.
 */
ColumnLayout {
    id: empty

    property string title
    property string explanation
    property string iconName
    property var hue: Brand.hue(0)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    Layout.topMargin: Kirigami.Units.gridUnit
    Layout.bottomMargin: Kirigami.Units.gridUnit
    spacing: Kirigami.Units.largeSpacing

    Item {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: Kirigami.Units.gridUnit * 4
        implicitHeight: implicitWidth

        Glow {
            anchors.centerIn: parent
            width: parent.width * 2.2
            height: width
            tint: empty.hue[1]
            strength: empty.dark ? 0.45 : 0.30
        }
        Rectangle {
            anchors.centerIn: parent
            width: Math.round(Kirigami.Units.gridUnit * 3.2)
            height: width
            radius: Math.round(width * 0.3)
            gradient: Gradient {
                GradientStop { position: 0; color: empty.hue[0] }
                GradientStop { position: 1; color: empty.hue[1] }
            }
            Sheen {
                visible: true
                radius: parent.radius
                fade: parent.height / 2
                light: Brand.markSheen
            }
            Kirigami.Icon {
                anchors.centerIn: parent
                implicitWidth: Kirigami.Units.iconSizes.medium
                implicitHeight: Kirigami.Units.iconSizes.medium
                source: empty.iconName
                color: Brand.onAccent
                isMask: true
            }
        }
    }
    QQC2.Label {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: empty.title
        color: Brand.text(empty.dark)
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeHeading
        font.bold: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }
    QQC2.Label {
        Layout.fillWidth: true
        visible: text !== ""
        horizontalAlignment: Text.AlignHCenter
        text: empty.explanation
        color: Brand.text2(empty.dark)
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }
}
