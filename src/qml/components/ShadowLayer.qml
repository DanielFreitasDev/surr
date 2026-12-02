import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * A camada ambiente da sombra de um degrau da escala (Brand.elevations):
 * larga e leve, desenhada por baixo da superfície (filho dela, z −1). A
 * camada de contato, curta e firme, fica na própria superfície (`shadow.*`
 * do ShadowedRectangle). As duas juntas contam uma luz só, de cima; uma
 * sombra só, larga e escura, é o "cinza embaixo de tudo" que o sistema
 * visual evita.
 *
 * O corpo é transparente: debaixo de uma superfície opaca ele não aparece, e
 * debaixo de uma translúcida (a barra de ações) a cor dela fica a dela. Por
 * software não há sombra nenhuma (o Kirigami a desenha por shader): quem
 * separa a superfície do fundo é a borda e o degrau de cor.
 */
Kirigami.ShadowedRectangle {
    id: layer

    property string level: "card"
    property bool dark: false
    /// O raio da superfície de cima.
    property real surfaceRadius: 0
    /// Multiplica o deslocamento e o tamanho: hover que levanta o cartão.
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
