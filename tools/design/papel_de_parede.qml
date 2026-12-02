/*
 * Papel de parede para o KWin aninhado (tools/design/kwin-aninhado.sh): uma
 * janela em tela cheia, clara ou escura, com duas manchas de cor como as de
 * um papel de parede, para a cápsula e a janela serem vistas por cima de
 * algo. Fica de pé o tempo do caso de teste (o roteiro captura nesse meio).
 *
 *   /usr/lib/qt6/bin/qmltestrunner -input tools/design/papel_de_parede.qml Papel::test_escuro
 *   /usr/lib/qt6/bin/qmltestrunner -input tools/design/papel_de_parede.qml Papel::test_claro
 *   (… Papel::test_movimentado: metade clara, metade escura, com faixas)
 *   (… Papel::test_palco_claro e Papel::test_palco_escuro: o palco do
 *    laboratório da cápsula em tela cheia, com as manchas em gradiente radial,
 *    sem borda; é o fundo das imagens do README, tools/design/readme.sh)
 */
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import QtQuick.Window
import QtTest

Item {
    id: root
    width: 64
    height: 64

    property string kind: "escuro"
    readonly property bool light: kind === "claro" || kind === "palco-claro"
    readonly property bool palco: kind === "palco-claro" || kind === "palco-escuro"

    Window {
        id: wall
        visible: true
        visibility: Window.FullScreen
        color: root.light ? "#dfe6f3" : "#1b1f2e"
        flags: Qt.FramelessWindowHint

        Rectangle {
            anchors.fill: parent
            visible: root.kind === "claro" || root.kind === "escuro"
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: root.light ? "#dfe6f3" : "#241b3a" }
                GradientStop { position: 1; color: root.light ? "#f6efe7" : "#0f1d33" }
            }
            Repeater {
                model: [{ x: 0.22, y: 0.35, r: 520, c: "#7c5cff" }, { x: 0.78, y: 0.8, r: 620, c: "#1fd1c1" }]
                delegate: Rectangle {
                    id: spot
                    required property var modelData
                    x: wall.width * modelData.x - modelData.r
                    y: wall.height * modelData.y - modelData.r
                    width: modelData.r * 2
                    height: width
                    radius: width / 2
                    gradient: Gradient {
                        orientation: Gradient.Vertical
                        GradientStop { position: 0; color: Qt.alpha(spot.modelData.c, 0) }
                        GradientStop { position: 0.5; color: Qt.alpha(spot.modelData.c, root.light ? 0.22 : 0.30) }
                        GradientStop { position: 1; color: Qt.alpha(spot.modelData.c, 0) }
                    }
                }
            }
        }
        // Palco: as cores e as manchas do laboratório da cápsula
        // (tools/capsulas/tst_laboratorio.qml) e dos cartões do README, com o
        // raio proporcional à altura da tela. O gradiente radial apaga a
        // mancha até a borda, sem o contorno do círculo dos modos acima.
        Shape {
            anchors.fill: parent
            visible: root.palco
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: wall.width
                    y2: 0
                    GradientStop { position: 0; color: root.light ? "#dfe6f3" : "#241b3a" }
                    GradientStop { position: 1; color: root.light ? "#f6efe7" : "#0f1d33" }
                }
                PathRectangle { width: wall.width; height: wall.height }
            }
            // Um ShapePath não é item: o Repeater não o cria, e as duas
            // manchas vão escritas.
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: wall.width * 0.22
                    centerY: wall.height * 0.3
                    centerRadius: wall.height * 0.67
                    focalX: centerX
                    focalY: centerY
                    GradientStop { position: 0; color: Qt.alpha("#7c5cff", root.light ? 0.28 : 0.35) }
                    GradientStop { position: 1; color: Qt.alpha("#7c5cff", 0) }
                }
                PathRectangle { width: wall.width; height: wall.height }
            }
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: wall.width * 0.8
                    centerY: wall.height * 0.75
                    centerRadius: wall.height * 0.79
                    focalX: centerX
                    focalY: centerY
                    GradientStop { position: 0; color: Qt.alpha("#1fd1c1", root.light ? 0.28 : 0.35) }
                    GradientStop { position: 1; color: Qt.alpha("#1fd1c1", 0) }
                }
                PathRectangle { width: wall.width; height: wall.height }
            }
        }
        // Movimentado: faixas claras e escuras sob onde a cápsula aparece,
        // o pior caso para a legibilidade.
        Row {
            anchors.fill: parent
            visible: root.kind === "movimentado"
            Repeater {
                model: 24
                delegate: Rectangle {
                    required property int index
                    width: wall.width / 24
                    height: wall.height
                    color: ["#f4f4f4", "#20242c", "#ffcf6b", "#3fb6ff", "#9bd18b", "#7c5cff"][index % 6]
                }
            }
        }
    }

    TestCase {
        name: "Papel"
        when: windowShown
        function test_escuro() { root.kind = "escuro"; wait(45000) }
        function test_claro() { root.kind = "claro"; wait(45000) }
        function test_movimentado() { root.kind = "movimentado"; wait(45000) }
        function test_palco_claro() { root.kind = "palco-claro"; wait(45000) }
        function test_palco_escuro() { root.kind = "palco-escuro"; wait(45000) }
    }
}
