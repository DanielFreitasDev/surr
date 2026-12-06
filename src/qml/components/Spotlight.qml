import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Light that follows the mouse on a card, as on websites: a soft glow in the
 * background and the border that lights up near the pointer.
 *
 * Both layers are drawn with the card's own shape (rounded rectangle),
 * without clipping. The radial gradient fades out by itself, so the glow
 * reaches the border and respects the corners. The previous version clipped
 * a square glow to a straight rectangle 6 px inside the border; with the
 * mouse near the border, the cut showed up as a square (Daniel's screenshot
 * on 2026-12-01, cards on the Transcription page).
 *
 * Works the same on the software renderer: only gradient and shape, no
 * MultiEffect.
 */
Item {
    id: spot

    /// Radius of the card's corners.
    property real radius: 14
    /// Width of the ring that lights up the border.
    property real edge: 1.5
    property color tint: Brand.violet
    /// Opacity of the background glow, at the center.
    property real strength: 0.25
    /// Opacity of the lit border, at the point closest to the mouse.
    property real edgeStrength: 0.7
    /// Reach of the background glow (radius, in pixels).
    property real reach: Kirigami.Units.gridUnit * 4.5
    /// Mouse position, in this item's coordinates.
    property real pointX: width / 2
    property real pointY: height / 2
    property bool active: false

    opacity: active ? 1 : 0
    visible: opacity > 0
    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
    }

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: spot.pointX
                centerY: spot.pointY
                focalX: centerX
                focalY: centerY
                centerRadius: spot.reach
                GradientStop { position: 0; color: Qt.alpha(spot.tint, spot.strength) }
                GradientStop { position: 0.45; color: Qt.alpha(spot.tint, spot.strength * 0.42) }
                GradientStop { position: 1; color: Qt.alpha(spot.tint, 0) }
            }
            PathRectangle {
                x: 0
                y: 0
                width: spot.width
                height: spot.height
                radius: spot.radius
            }
        }
    }

    // The lit border: two rounded rectangles in the same path, with the
    // even-odd rule, become a ring the width of the border.
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: "transparent"
            fillRule: ShapePath.OddEvenFill
            fillGradient: RadialGradient {
                centerX: spot.pointX
                centerY: spot.pointY
                focalX: centerX
                focalY: centerY
                centerRadius: spot.reach * 0.8
                GradientStop { position: 0; color: Qt.alpha(spot.tint, spot.edgeStrength) }
                GradientStop { position: 1; color: Qt.alpha(spot.tint, 0) }
            }
            PathRectangle {
                x: 0
                y: 0
                width: spot.width
                height: spot.height
                radius: spot.radius
            }
            PathRectangle {
                x: spot.edge
                y: spot.edge
                width: Math.max(0, spot.width - 2 * spot.edge)
                height: Math.max(0, spot.height - 2 * spot.edge)
                radius: Math.max(0, spot.radius - spot.edge)
            }
        }
    }
}
