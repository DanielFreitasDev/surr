import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Cartão: a superfície onde moram as linhas de um grupo. Borda de 1 px e
 * sombra difusa no claro; no escuro a sombra quase não se vê, então quem
 * separa o cartão do fundo é o degrau de cor e a borda.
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
    shadow.size: dark ? 12 : 18
    shadow.yOffset: dark ? 2 : 4
    shadow.color: Brand.shadow(dark)

    Behavior on border.color {
        ColorAnimation { duration: Kirigami.Units.longDuration }
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: card.padding
        spacing: 0
    }
}
