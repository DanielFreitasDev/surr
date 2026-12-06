import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Card: the surface where the rows of a group live, at the "card" step of the
 * elevation scale (Brand.elevations): 1 px border, contact shadow on the card
 * itself and the ambient one underneath (ShadowLayer). In dark the shadow is
 * barely visible, so what separates the card from the background is the color
 * step, the border and the line of light on top (Sheen).
 *
 * The shadow (ShadowedRectangle) is drawn outside the item and ignores the
 * scrollable area's clipping — that is why the page keeps `layer.enabled`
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
