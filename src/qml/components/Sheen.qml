import QtQuick
import QtQuick.Shapes
import "Brand.js" as Brand

/*
 * O fio de luz no topo de uma superfície elevada, no escuro: um anel de 1 px
 * por dentro da borda que se apaga em `fade` px. No escuro a sombra quase
 * não se vê, e é esse fio que diz "isto está acima", com a luz vindo de cima
 * (a mesma regra da cápsula Clássica). No claro ele não existe: a sombra já
 * conta a altura.
 *
 * A borda de luz dos quadrados de cor (marca, ícone de página) é o mesmo
 * desenho, nos dois temas: `light: Brand.markSheen` e `visible: true`.
 *
 * Desenhado com Shape, e não com borda de Rectangle, para acompanhar a curva
 * do canto e sair igual por software.
 */
Shape {
    id: sheen

    property bool dark: false
    /// O raio da superfície (o anel fica por dentro da borda dela).
    property real radius: 0
    /// A espessura da borda da superfície.
    property real inset: 1
    /// Até onde a luz desce, em px.
    property real fade: 24
    /// A cor da luz no topo.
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
