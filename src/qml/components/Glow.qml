import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Brilho difuso: um gradiente radial que se apaga até a borda. É o "aurora"
 * do banner sem desfoque de verdade — gradiente custa quase nada e aparece
 * igual no renderizador por software, onde um blur (MultiEffect) sumiria.
 */
Shape {
    id: glow

    property color tint: Brand.violet
    property real strength: 0.4

    // Troca de página: a cor escorre devagar (segue a velocidade do Plasma).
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
