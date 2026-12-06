import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Diffuse glow: a radial gradient that fades out to the edge. It is the
 * banner's "aurora" without a real blur — a gradient costs almost nothing
 * and looks the same on the software renderer, where a blur (MultiEffect) would vanish.
 */
Shape {
    id: glow

    property color tint: Brand.violet
    property real strength: 0.4

    // Page switch: the color flows slowly (follows Plasma's speed).
    Behavior on tint {
        ColorAnimation { duration: Kirigami.Units.veryLongDuration * 2; easing.type: Easing.InOutQuad }
    }

    ShapePath {
        strokeColor: "transparent"
        fillGradient: RadialGradient {
            centerX: glow.width / 2
            centerY: glow.height / 2
            centerRadius: Math.min(glow.width, glow.height) / 2
            focalX: centerX
            focalY: centerY
            GradientStop { position: 0; color: Qt.alpha(glow.tint, glow.strength) }
            GradientStop { position: 0.45; color: Qt.alpha(glow.tint, glow.strength * 0.45) }
            GradientStop { position: 1; color: Qt.alpha(glow.tint, 0) }
        }
        PathRectangle {
            x: 0
            y: 0
            width: glow.width
            height: glow.height
        }
    }
}
