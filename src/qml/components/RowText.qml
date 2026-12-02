import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand
import "../capsules/CapsuleTokens.js" as CapsuleTokens

/*
 * O texto de uma linha: ícone opcional num quadradinho tingido, o título e a
 * descrição logo abaixo. A descrição fica sempre à vista: dica escondida em
 * tooltip some justamente para quem mais precisa dela.
 *
 * O ícone tem o matiz da página, com a luminosidade (OKLCH) movida só o
 * necessário para ler sobre o quadradinho: 3:1 no claro (o mínimo de
 * componente) e 4,5:1 no escuro. Antes ele era a ponta escura do par da
 * página nos dois temas, e no escuro o violeta da Transcrição e do
 * Aplicativo ficava a 2,46:1, sumindo (build-design/f5/icone-linha/). O piso
 * é maior no escuro porque a razão do WCAG 2 superestima o contraste de cor
 * escura sobre fundo escuro: o mesmo 3:1 parece mais fraco ali. No claro,
 * só o âmbar da Cápsula (2,45:1) muda.
 */
RowLayout {
    id: rowText

    property string title
    property string description
    property string iconName
    property color tint: Brand.accent(dark)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    /// O quadradinho, já composto sobre o cartão.
    readonly property color tile: Qt.tint(Brand.card(dark), Qt.alpha(tint, dark ? 0.16 : 0.11))
    /// O ícone: o matiz do tint, legível sobre o quadradinho.
    readonly property color glyph: CapsuleTokens.legibleOn(tint, tile, dark ? Brand.rowIconContrast.dark
                                                                         : Brand.rowIconContrast.light, dark)

    spacing: Kirigami.Units.largeSpacing

    Rectangle {
        visible: rowText.iconName !== ""
        Layout.alignment: Qt.AlignTop
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.9)
        implicitHeight: implicitWidth
        radius: Brand.radiusSmall + 2
        color: rowText.tile

        Kirigami.Icon {
            anchors.centerIn: parent
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            source: rowText.iconName
            color: rowText.glyph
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
            text: Brand.typeset(rowText.description)
            color: Brand.text2(rowText.dark)
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            lineHeight: 1.15
        }
    }
}
