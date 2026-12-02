import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

/*
 * O texto de uma pílula que liga e desliga ("Só favoritos", os chips de fase
 * da Cápsula): em negrito quando marcada, mas sempre com a largura do
 * negrito. Sem isso, marcar alargava a pílula 3–4 px e, numa Flow, empurrava
 * as vizinhas: o estado mudava o layout, e a §7 do sistema visual pede
 * estados sem salto.
 *
 * A fonte é a do tema em pontos (`pointSize`), como em toda a janela.
 */
Item {
    id: root

    property string text: ""
    property color color: Kirigami.Theme.textColor
    /// Marcada: o texto em negrito (a largura não muda).
    property bool strong: false
    /// O tamanho em pontos; o padrão é o da fonte do tema.
    property real pointSize: Kirigami.Theme.defaultFont.pointSize

    implicitWidth: Math.ceil(bold.advanceWidth)
    implicitHeight: label.implicitHeight

    TextMetrics {
        id: bold
        font.family: label.font.family
        font.pointSize: root.pointSize
        font.bold: true
        text: root.text
    }

    QQC2.Label {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.color
        font.pointSize: root.pointSize
        font.bold: root.strong
        textFormat: Text.PlainText
    }
}
