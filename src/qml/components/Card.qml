import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Cartão: a superfície onde moram as linhas de um grupo, no degrau "card" da
 * escala de elevação (Brand.elevations): borda de 1 px, sombra de contato no
 * próprio cartão e a ambiente por baixo (ShadowLayer). No escuro a sombra
 * quase não se vê, então quem separa o cartão do fundo é o degrau de cor, a
 * borda e o fio de luz no topo (Sheen).
 *
 * A sombra (ShadowedRectangle) é desenhada fora do item e ignora o recorte da
 * área rolável — por isso a página continua com `layer.enabled`
 * (gotcha-formcard-pinta-fora-do-recorte.md).
 */
Kirigami.ShadowedRectangle {
    id: card

    default property alias content: column.data
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    property real padding: 0
    property bool highlighted: false

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + padding * 2

    radius: Brand.radiusCard
    color: Brand.card(dark)
    border.width: 1
    border.color: highlighted ? Qt.alpha(Brand.accent(dark), 0.55) : Brand.border(dark)
    shadow.size: Brand.shadowShape("card", "contact")[1]
    shadow.yOffset: Brand.shadowShape("card", "contact")[0]
    shadow.color: Brand.shadowTint("card", "contact", dark)

    Behavior on border.color {
        ColorAnimation { duration: Kirigami.Units.longDuration }
    }

    ShadowLayer {
        level: "card"
        dark: card.dark
        surfaceRadius: card.radius
    }
    Sheen {
        dark: card.dark
        radius: card.radius
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: card.padding
        spacing: 0
    }
}
