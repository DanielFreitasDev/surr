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
 * <estilo>-<fundo>-<n>-<fase>-tema-<tema>.png (a cápsula clara e a escura,
 * cada uma sobre papel de parede escuro e claro), mais a miniatura parada da
 * galeria, os tamanhos Pequeno e Grande (gravando e no erro), a cápsula em
 * cima e o erro longo (elide), nos dois temas.
 */
import QtQuick
import QtQuick.Shapes
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles
import "../design/captura.js" as Captura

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
        id: test
        name: "Laboratorio"
        when: windowShown

        function init() {
            failOnWarning(/./)
            capsule.live = true
            capsule.sizeId = "medium"
            capsule.placement = "bottom"
            capsule.colorChoice = ""
            capsule.themeChoice = "dark"
            capsule.state = 0
            lab.light = false
        }

        function test_estilo_data() {
            return Styles.styles.map(st => ({ tag: st.id, id: st.id }))
        }

        // A foto inteira também por software em escala 2 (tools/design/captura.js).
        function shoot(name) {
            Captura.whole(test, stage, pixelFrame, Screen.devicePixelRatio).save(name + ".png")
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
            for (const theme of ["escuro", "claro"]) {
                capsule.themeChoice = theme === "claro" ? "light" : "dark"
                const tag = "-tema-" + theme
                for (const light of [false, true]) {
                    lab.light = light
                    for (const [state, name, message] of phases) {
                        enter(state, message)
                        shoot(row.id + (light ? "-claro-" : "-escuro-") + name + tag)
                    }
                    capsule.state = 0
                    wait(300)
                }
            }
            lab.light = false

            // Cabe na janela da cápsula, com a folga do lado da tela.
            const item = capsule.styleItem
            verify(item, "o estilo carregou")
            verify(item.implicitWidth > 0 && item.implicitWidth <= Styles.canvas.width - 2 * Styles.canvas.pad,
                   "largura " + item.implicitWidth)
            verify(item.implicitHeight > 0 && item.implicitHeight <= Styles.canvas.height - 2 * Styles.canvas.pad,
                   "altura " + item.implicitHeight)

            for (const theme of ["escuro", "claro"]) {
                capsule.themeChoice = theme === "claro" ? "light" : "dark"
                lab.light = theme === "claro"
                const tag = "-tema-" + theme
                enter(5, "Não foi possível falar com o servidor: o tempo se esgotou depois de 30 segundos sem nenhuma resposta.")
                shoot(row.id + "-5b-erro-longo" + tag)

                capsule.live = false
                enter(2, "")
                shoot(row.id + "-galeria-parada" + tag)
                capsule.live = true

                for (const size of ["small", "large"]) {
                    capsule.sizeId = size
                    enter(2, "")
                    shoot(row.id + "-tamanho-" + size + tag)
                    enter(5, "A Groq recusou a chave de API.")
                    shoot(row.id + "-tamanho-" + size + "-erro" + tag)
                }
                capsule.sizeId = "medium"
                capsule.placement = "top"
                enter(2, "")
                shoot(row.id + "-em-cima" + tag)
                capsule.placement = "bottom"
                capsule.state = 0
                wait(300)
            }
            lab.light = false
        }
    }

    // A moldura da foto inteira (tools/design/captura.js): vazia, não desenha nada.
    Item { id: pixelFrame }
}
