/*
 * Laboratório da cápsula: renderiza cada estilo em cada fase, em PNG, lendo o
 * QML direto de src/qml/capsules — sem compilar nada.
 *
 *   cd <pasta-de-saída>
 *   QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner \
 *       -input <repo>/tools/capsulas/tst_laboratorio.qml [Laboratorio::test_estilo:<id>]
 *
 * Sem o filtro, renderiza todos os estilos. Por software (offscreen) os
 * efeitos de GPU somem (MultiEffect não desenha); para vê-los, o mesmo
 * comando dentro de
 *   xvfb-run -a -s "-screen 0 1920x1200x24" env QT_QPA_PLATFORM=xcb …
 *
 * Qualquer aviso do QML reprova o estilo. Os arquivos saem na pasta atual:
 * <estilo>-<fundo>-<n>-<fase>.png, mais a miniatura parada da galeria, os
 * três tamanhos, a cápsula em cima e o erro longo (elide).
 */
import QtQuick
import QtQuick.Shapes
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles

Item {
    id: lab
    width: 760
    height: 240

    property bool light: false

    Rectangle {
        id: stage
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: lab.light ? "#dfe6f3" : "#241b3a" }
            GradientStop { position: 1; color: lab.light ? "#f6efe7" : "#0f1d33" }
        }

        // Duas manchas de cor, como num papel de parede.
        Repeater {
            model: [
                { x: 0.22, y: 0.3, r: 160, c: "#7c5cff" },
                { x: 0.8, y: 0.75, r: 190, c: "#1fd1c1" }
            ]
            delegate: Shape {
                id: blob
                required property var modelData
                x: stage.width * modelData.x - modelData.r
                y: stage.height * modelData.y - modelData.r
                width: modelData.r * 2
                height: modelData.r * 2
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: blob.modelData.r
                        centerY: blob.modelData.r
                        focalX: centerX
                        focalY: centerY
                        centerRadius: blob.modelData.r
                        GradientStop { position: 0; color: Qt.alpha(blob.modelData.c, lab.light ? 0.28 : 0.35) }
                        GradientStop { position: 1; color: Qt.alpha(blob.modelData.c, 0) }
                    }
                    PathRectangle { width: blob.width; height: blob.height }
                }
            }
        }

        CapsuleView {
            id: capsule
            anchors.centerIn: parent
            width: canvasWidth
            height: canvasHeight
        }
    }

    TestCase {
        name: "Laboratorio"
        when: windowShown

        function init() {
            failOnWarning(/./)
            capsule.live = true
            capsule.sizeId = "medium"
            capsule.placement = "bottom"
            capsule.colorChoice = ""
            capsule.state = 0
            lab.light = false
        }

        function test_estilo_data() {
            return Styles.styles.map(st => ({ tag: st.id, id: st.id }))
        }

        function shoot(name) {
            grabImage(stage).save(name + ".png")
        }

        function enter(state, message) {
            capsule.message = message
            capsule.level = 0.7
            capsule.seconds = 3.2
            capsule.state = state
            wait(650)
        }

        function test_estilo(row) {
            capsule.styleId = row.id
            const phases = [
                [1, "1-preparando", ""],
                [2, "2-gravando", ""],
                [3, "3-transcrevendo", ""],
                [4, "4-pronto", ""],
                [5, "5-erro", "A Groq recusou a chave de API."],
                [6, "6-carregando-modelo", ""],
                [7, "7-refinando", ""],
                [8, "8-aviso", "Não ouvi fala"]
            ]
            for (const light of [false, true]) {
                lab.light = light
                for (const [state, name, message] of phases) {
                    enter(state, message)
                    shoot(row.id + (light ? "-claro-" : "-escuro-") + name)
                }
                capsule.state = 0
                wait(300)
            }
            lab.light = false

            // Cabe na janela da cápsula, com a folga do lado da tela.
            const item = capsule.styleItem
            verify(item, "o estilo carregou")
            verify(item.implicitWidth > 0 && item.implicitWidth <= Styles.canvas.width - 2 * Styles.canvas.pad,
                   "largura " + item.implicitWidth)
            verify(item.implicitHeight > 0 && item.implicitHeight <= Styles.canvas.height - 2 * Styles.canvas.pad,
                   "altura " + item.implicitHeight)

            enter(5, "Não foi possível falar com o servidor: o tempo se esgotou depois de 30 segundos sem nenhuma resposta.")
            shoot(row.id + "-escuro-5b-erro-longo")

            capsule.live = false
            enter(2, "")
            shoot(row.id + "-galeria-parada")
            capsule.live = true

            for (const size of ["small", "large"]) {
                capsule.sizeId = size
                enter(2, "")
                shoot(row.id + "-tamanho-" + size)
            }
            capsule.sizeId = "medium"
            capsule.placement = "top"
            enter(2, "")
            shoot(row.id + "-em-cima")
            capsule.state = 0
        }
    }
}
