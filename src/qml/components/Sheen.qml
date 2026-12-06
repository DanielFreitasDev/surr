import QtQuick
import QtQuick.Shapes
import "Brand.js" as Brand

/*
 * The thin line of light on top of an elevated surface, in dark: a 1 px ring
 * inside the border that fades out over `fade` px. In dark the shadow is
 * barely visible, and it is this line that says "this is above", with the
 * light coming from above (the same rule as the Classic capsule). In light
 * it does not exist: the shadow already conveys the height.
 *
 * The light border of the color squares (mark, page icon) is the same
 * drawing, in both themes: `light: Brand.markSheen` and `visible: true`.
 *
 * Drawn with Shape, and not with a Rectangle border, to follow the curve
 * of the corner and come out the same in software.
 */
Shape {
    id: sheen

    property bool dark: false
    /// The surface's radius (the ring sits inside its border).
    property real radius: 0
    /// The thickness of the surface's border.
    property real inset: 1
    /// How far the light descends, in px.
    property real fade: 24
    /// The color of the light at the top.
    property color light: Brand.sheen(true)

    anchors.fill: parent
    visible: dark
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeColor: "transparent"
        fillRule: ShapePath.OddEvenFill
        fillGradient: LinearGradient {
            x1: 0
            y1: sheen.inset
            x2: 0
            y2: sheen.inset + sheen.fade
            GradientStop { position: 0; color: sheen.light }
            GradientStop { position: 1; color: Qt.alpha(sheen.light, 0) }
        }
        PathRectangle {
            x: sheen.inset
            y: sheen.inset
            width: sheen.width - 2 * sheen.inset
            height: sheen.height - 2 * sheen.inset
            radius: Math.max(0, sheen.radius - sheen.inset)
        }
        PathRectangle {
            x: sheen.inset + 1
            y: sheen.inset + 1
            width: sheen.width - 2 * sheen.inset - 2
            height: sheen.height - 2 * sheen.inset - 2
            radius: Math.max(0, sheen.radius - sheen.inset - 1)
        }
    }
}
