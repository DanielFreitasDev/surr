import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Uma tecla desenhada, com a borda de baixo mais escura dando a altura da
 * tecla de verdade — a mesma "Pause" do banner do README. Mostra o atalho que
 * o sistema registrou de fato (vindo do daemon), nunca um palpite.
 */
Item {
    id: keycap

    property string text
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property int depth: 3

    implicitWidth: Math.max(implicitHeight * 1.15, label.implicitWidth + Math.round(Kirigami.Units.gridUnit * 1.3))
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.0)

    Rectangle {
        anchors.fill: parent
        radius: Brand.radiusSmall + 2
        color: keycap.dark ? "#07060f" : "#c4bfda"
    }
    Rectangle {
        id: face
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.bottomMargin: keycap.depth
        radius: Brand.radiusSmall + 2
        gradient: Gradient {
            GradientStop { position: 0; color: keycap.dark ? "#38355a" : "#ffffff" }
            GradientStop { position: 1; color: keycap.dark ? "#29273f" : "#f0eef8" }
        }
        border.width: 1
        border.color: keycap.dark ? Brand.alpha("#ffffff", 0.16) : Brand.alpha("#1b1640", 0.14)

        QQC2.Label {
            id: label
            anchors.centerIn: parent
            text: keycap.text
            color: Brand.text(keycap.dark)
            font.bold: true
            textFormat: Text.PlainText
        }
    }

    Accessible.role: Accessible.StaticText
    Accessible.name: text
}
