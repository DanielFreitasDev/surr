import QtQuick
import org.kde.kirigami as Kirigami

/*
 * O ícone de uma página (barra lateral e cabeçalho), na cor pedida nos dois
 * renderizadores.
 *
 * Os ícones simbólicos do Breeze trazem a classe de cor do tema e são
 * recoloridos ao rasterizar: funciona também por software. O "media-record"
 * (o ponto da Cápsula) é a exceção: o Breeze grava o vermelho #da4453 no
 * SVG, e só o tingimento por shader (`isMask`, GPU) o recolore. Por software
 * ele saía vermelho na barra lateral e vermelho sobre laranja no cabeçalho
 * (achado A14, `build-design/aud/icone-capsula-sw-gpu.png`). Para ele, o
 * mesmo desenho (um disco de raio 6 num quadrado de 16) é feito aqui, com
 * diâmetro par para cair centrado na grade.
 */
Item {
    id: root

    /// O nome do ícone no tema.
    property string name: ""
    property color color: Kirigami.Theme.textColor

    readonly property bool dot: name === "media-record-symbolic"

    implicitWidth: Kirigami.Units.iconSizes.small
    implicitHeight: implicitWidth

    Kirigami.Icon {
        anchors.fill: parent
        visible: !root.dot
        source: root.dot ? "" : root.name
        color: root.color
        isMask: true
    }

    Rectangle {
        anchors.centerIn: parent
        visible: root.dot
        width: 2 * Math.round(Math.min(root.width, root.height) * 6 / 16)
        height: width
        radius: width / 2
        color: root.color
    }
}
