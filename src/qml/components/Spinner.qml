import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Indicador de "trabalhando": um arco no acento girando sobre um anel claro.
 * Desenhado com Shapes (nítido em qualquer escala e também no renderizador
 * por software dos instantâneos).
 */
Item {
    id: spinner

    property bool running: true
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    property real thickness: Math.max(2, Math.round(width / 9))

    implicitWidth: Kirigami.Units.iconSizes.smallMedium
    implicitHeight: implicitWidth

    Shape {
        id: shape
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: Qt.alpha(Brand.accent(spinner.dark), 0.18)
            strokeWidth: spinner.thickness
            fillColor: "transparent"
            PathAngleArc {
                centerX: spinner.width / 2
                centerY: spinner.height / 2
                radiusX: spinner.width / 2 - spinner.thickness
                radiusY: radiusX
                startAngle: 0
                sweepAngle: 360
            }
        }
        ShapePath {
            strokeColor: Brand.accent(spinner.dark)
            strokeWidth: spinner.thickness
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: spinner.width / 2
                centerY: spinner.height / 2
                radiusX: spinner.width / 2 - spinner.thickness
                radiusY: radiusX
                startAngle: -90
                sweepAngle: 100
            }
        }

        RotationAnimator on rotation {
            running: spinner.running && spinner.visible
            from: 0
            to: 360
            duration: 900
            loops: Animation.Infinite
        }
    }

    Accessible.role: Accessible.Animation
}
