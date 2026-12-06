import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * The ambient shadow layer of a step on the scale (Brand.elevations): wide
 * and light, drawn underneath the surface (its child, z −1). The contact
 * layer, short and firm, sits on the surface itself (`shadow.*` of the
 * ShadowedRectangle). Together they tell a single light, from above; a
 * single wide, dark shadow is the "gray under everything" that the visual
 * system avoids.
 *
 * The body is transparent: under an opaque surface it does not show, and
 * under a translucent one (the action bar) its color stays its own. In
 * software there is no shadow at all (Kirigami draws it by shader): what
 * separates the surface from the background is the border and the color step.
 */
Kirigami.ShadowedRectangle {
    id: layer

    property string level: "card"
    property bool dark: false
    /// The radius of the surface on top.
    property real surfaceRadius: 0
    /// Multiplies the offset and the size: hover that lifts the card.
    property real lift: 1

    readonly property var shape: Brand.shadowShape(level, "ambient")

    z: -1
    anchors.fill: parent
    radius: surfaceRadius
    color: "transparent"
    shadow.size: Math.round(shape[1] * lift)
    shadow.yOffset: Math.round(shape[0] * lift)
    shadow.color: Brand.shadowTint(level, "ambient", dark)
}
