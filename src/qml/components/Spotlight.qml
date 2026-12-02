import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Luz que segue o mouse num cartão, como nos sites: um brilho suave no fundo
 * e a borda que acende perto do ponteiro.
 *
 * As duas camadas são desenhadas com a própria forma do cartão (retângulo
 * arredondado), sem recorte. O gradiente radial se apaga sozinho, então o
 * brilho chega até a borda e respeita os cantos. A versão anterior recortava
 * um brilho quadrado num retângulo reto 6 px para dentro da borda; com o mouse
 * perto da borda, o corte aparecia como um quadrado (captura do Daniel em
 * 2026-12-01, cartões da página Transcrição).
 *
 * Funciona igual no renderizador por software: só gradiente e forma, sem
 * MultiEffect.
 */
Item {
    id: spot

    /// Raio dos cantos do cartão.
    property real radius: 14
    /// Largura do anel que acende a borda.
    property real edge: 1.5
    property color tint: Brand.violet
    /// Opacidade do brilho do fundo, no centro.
    property real strength: 0.25
    /// Opacidade da borda acesa, no ponto mais perto do mouse.
    property real edgeStrength: 0.7
    /// Alcance do brilho do fundo (raio, em pixels).
    property real reach: Kirigami.Units.gridUnit * 4.5
    /// Posição do mouse, nas coordenadas deste item.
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

    // A borda acesa: dois retângulos arredondados no mesmo caminho, com a
    // regra par-ímpar, viram um anel da largura da borda.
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
