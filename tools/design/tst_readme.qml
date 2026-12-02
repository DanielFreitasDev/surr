/*
 * As imagens do README que mostram a cápsula, desenhadas pelo QML da própria
 * cápsula (src/qml/capsules): os estados da Clássica (capsula-estados) e a
 * galeria dos dez estilos (capsulas), cada cápsula no tema escuro e no claro,
 * sobre o palco do laboratório (tools/capsulas/tst_laboratorio.qml).
 *
 * Roda dentro do KWin aninhado, na escala 2, pelo tools/design/readme.sh: lá o
 * texto sai em tons de cinza (a saída virtual não informa subpixel, e o README
 * é visto em qualquer tela: A06 do PLANO) e os efeitos de GPU aparecem.
 *
 * Cada composição é fotografada duas vezes, sobre preto e sobre branco: o
 * readme.py tira das duas o fundo transparente exato (a borda suavizada dos
 * cartões incluída), e a imagem assenta no tema claro e no escuro do GitHub.
 * Por isso as cápsulas ficam paradas (`live: false`, o quadro da galeria das
 * Configurações): as duas fotos têm de ser iguais fora do fundo.
 *
 * Salva na pasta atual <composição>-sobre-<preto|branco>.png.
 */
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles

Rectangle {
    id: root

    /// A composição à mostra; as outras ficam escondidas (a janela tem o
    /// tamanho da maior e não muda: redimensionar no Wayland espera o
    /// compositor).
    property string mostrar: "estados"

    readonly property int vao: 12
    /// Folga em volta: a borda suavizada do cartão não encosta no corte.
    readonly property int margem: 8

    color: "#000000"
    width: Math.max(estados.width, galeria.width)
    height: Math.max(estados.height, galeria.height)

    // O palco do laboratório (gradiente e duas manchas de cor, como num papel
    // de parede), num cartão de cantos redondos. Cada mancha é preenchida no
    // mesmo retângulo redondo: o cartão já sai recortado, sem máscara.
    component Palco: Shape {
        id: palco

        property bool light: false
        readonly property real raio: 14

        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: 0
                y1: 0
                x2: palco.width
                y2: 0
                GradientStop { position: 0; color: palco.light ? "#dfe6f3" : "#241b3a" }
                GradientStop { position: 1; color: palco.light ? "#f6efe7" : "#0f1d33" }
            }
            PathRectangle { width: palco.width; height: palco.height; radius: palco.raio }
        }
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: palco.width * 0.22
                centerY: palco.height * 0.3
                centerRadius: 160
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0; color: Qt.alpha("#7c5cff", palco.light ? 0.28 : 0.35) }
                GradientStop { position: 1; color: Qt.alpha("#7c5cff", 0) }
            }
            PathRectangle { width: palco.width; height: palco.height; radius: palco.raio }
        }
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: palco.width * 0.8
                centerY: palco.height * 0.75
                centerRadius: 190
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0; color: Qt.alpha("#1fd1c1", palco.light ? 0.28 : 0.35) }
                GradientStop { position: 1; color: Qt.alpha("#1fd1c1", 0) }
            }
            PathRectangle { width: palco.width; height: palco.height; radius: palco.raio }
        }
        // Fio de contorno: o cartão claro some no branco do GitHub claro, e o
        // escuro no fundo do GitHub escuro, sem ele.
        ShapePath {
            fillColor: "transparent"
            strokeWidth: 1
            strokeColor: palco.light ? Qt.rgba(0.11, 0.09, 0.19, 0.12) : Qt.rgba(1, 1, 1, 0.10)
            PathRectangle {
                x: 0.5
                y: 0.5
                width: palco.width - 1
                height: palco.height - 1
                radius: palco.raio - 0.5
            }
        }
    }

    // Um cartão: o palco com a cápsula no meio, parada.
    component Cartao: Item {
        id: cartao

        property bool light: false
        property string styleId: "classica"
        property int fase: 2
        property string rotulo: ""

        width: 560
        height: 128
        // O brilho dos estilos se apaga em 24 px; o cartão tem folga para
        // isso, e o corte só garante que nada sai dele.
        clip: true

        Palco {
            anchors.fill: parent
            light: cartao.light
        }

        CapsuleView {
            id: capsula

            readonly property real alturaDoEstilo: capsula.styleItem ? capsula.styleItem.height : 0

            // Na janela do daemon a cápsula encosta embaixo (a folga do lado
            // da tela); aqui o meio dela vai para o meio do cartão.
            x: Math.round((cartao.width - width) / 2)
            y: Math.round(cartao.height / 2 - (height - edgeInset - alturaDoEstilo / 2))
            width: canvasWidth
            height: canvasHeight
            styleId: cartao.styleId
            themeChoice: cartao.light ? "light" : "dark"
            systemDark: !cartao.light
            live: false
            state: cartao.fase
            level: 0.7
            seconds: 3.2
        }

        Text {
            visible: cartao.rotulo !== ""
            text: cartao.rotulo
            x: 14
            y: 9
            // No README a galeria aparece a ~0,63 do tamanho lógico: 18 px
            // viram ~11 px na tela, o tamanho do rótulo da galeria da 0.4.
            font.pixelSize: 18
            font.weight: Font.DemiBold
            color: cartao.light ? "#1b1830" : "#ffffff"
            opacity: 0.86
        }
    }

    // Os estados da Clássica: gravando, transcrevendo, pronto; o tema escuro
    // em cima, o claro embaixo.
    Column {
        id: estados
        visible: root.mostrar === "estados"
        padding: root.margem
        spacing: root.vao

        Repeater {
            model: [false, true]
            delegate: Row {
                id: linha
                required property bool modelData
                spacing: root.vao

                Repeater {
                    model: [2, 3, 4]
                    delegate: Cartao {
                        required property int modelData
                        width: 400
                        light: linha.modelData
                        fase: modelData
                    }
                }
            }
        }
    }

    // Galeria: um estilo por linha, o escuro à esquerda e o claro à direita
    // (o tema é a coluna, o estilo é a linha). Com duas colunas de estilos,
    // cada um com o escuro em cima do claro, as faixas escuras e claras se
    // alternavam pela largura toda e o par se confundia com o vizinho
    // (build-design/f6/readme/alternativas-galeria-720.png).
    Column {
        id: galeria
        visible: root.mostrar === "galeria"
        padding: root.margem
        spacing: root.vao

        Repeater {
            model: Styles.styles
            delegate: Row {
                id: par
                required property var modelData
                spacing: root.vao

                Cartao {
                    styleId: par.modelData.id
                    rotulo: par.modelData.name
                }
                Cartao {
                    styleId: par.modelData.id
                    light: true
                }
            }
        }
    }

    TestCase {
        name: "Readme"
        when: windowShown

        function init() {
            failOnWarning(/./)
        }

        function fotografar(composicao, item, nome) {
            root.mostrar = composicao
            // As molas de largura dos estilos assentam em menos de 1 s.
            wait(1200)
            for (const fundo of ["preto", "branco"]) {
                root.color = fundo === "preto" ? "#000000" : "#ffffff"
                wait(200)
                grabImage(item).save(nome + "-sobre-" + fundo + ".png")
            }
        }

        function test_estados() {
            fotografar("estados", estados, "capsula-estados")
        }

        function test_galeria() {
            fotografar("galeria", galeria, "capsulas")
        }
    }
}
