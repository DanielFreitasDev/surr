import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * Clássica: a cápsula de sempre (a única até a 0.3.1) e o padrão. Pílula
 * sólida, ponto que pulsa, 18 barras de nível e pontinhos enquanto trabalha.
 *
 * Escura: as medidas, cores e tempos da cápsula antiga, com a sombra em duas
 * camadas tingidas (contato e ambiente, CapsuleTokens.js) e uma linha de luz
 * no topo, por dentro da borda: é o que diz "isto flutua" no escuro, onde a
 * sombra mal aparece. Clara: a mesma pílula quase branca, borda que a separa
 * de um papel de parede branco mesmo sem sombra (software), texto na cor do
 * texto da janela e a cor escolhida escurecida até ler sobre o branco.
 *
 * Grade de pixels: toda medida passa por px(), e as barras têm altura par
 * numa faixa de altura fixa; assim cada barra fica simétrica em volta da
 * linha do meio em qualquer tamanho (antes, a cápsula ampliada pronta deixava
 * barras de 3, 2, 2, 2 px).
 *
 * A borda é opaca, já misturada com o corpo: o ShadowedRectangle pinta a
 * borda sobre a sombra, e uma borda translúcida deixaria o papel de parede
 * vazar num anel na borda suavizada.
 */
CapsuleStyle {
    id: s

    designWidth: 324
    designHeight: 60
    scalesItself: true

    /// Altura par, em pixels: a barra fica simétrica em volta do meio.
    function even(v) {
        return Math.max(2, 2 * Math.round(v * s.unit / 2))
    }

    Item {
        id: capsule
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.92
        Behavior on opacity { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutBack } }

        // Sombra ambiente: larga e suave, desenhada por um corpo igual por
        // baixo (o de cima cobre o miolo). Só existe com GPU.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: Tokens.body(s.dark)
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        // Corpo, borda e a sombra de contato (curta, colada).
        Kirigami.ShadowedRectangle {
            id: body
            anchors.fill: parent
            radius: height / 2
            color: Tokens.body(s.dark)
            border.color: Tokens.edge(s.dark)
            border.width: 1
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }
        // Linha de luz no topo, por dentro da borda (anel de 1 px que se
        // apaga até a metade da altura). No claro é transparente.
        Shape {
            anchors.fill: parent
            visible: s.dark
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 1
                    x2: 0
                    y2: body.height / 2
                    GradientStop { position: 0; color: Tokens.sheen(s.dark) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
                PathRectangle { x: 2; y: 2; width: body.width - 4; height: body.height - 4; radius: (body.height - 4) / 2 }
            }
        }

        Row {
            anchors.centerIn: parent
            spacing: s.px(12)

            // Ponto de gravação: pulsa enquanto grava, fica parado no resto.
            Rectangle {
                id: dot
                anchors.verticalCenter: parent.verticalCenter
                width: s.px(11)
                height: width
                radius: width / 2
                color: s.tone

                SequentialAnimation on opacity {
                    running: s.listening && s.animating
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.35; duration: 620; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1.0; duration: 620; easing.type: Easing.InOutSine }
                }
                // Ao sair da gravação a animação para onde estiver; devolve
                // o ponto à opacidade cheia para os estados seguintes.
                Connections {
                    target: s
                    function onListeningChanged() {
                        if (!s.listening) {
                            dot.opacity = 1
                        }
                    }
                }

                // "Preparando" é visualmente distinto de "gravando": o
                // dispositivo leva ~140 ms até a primeira amostra, e dizer
                // "gravando" antes disso faria o usuário falar no vazio.
                Rectangle {
                    anchors.centerIn: parent
                    width: s.px(20)
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: s.tone
                    border.width: 1.5 * s.unit
                    visible: s.preparing
                    opacity: 0.5
                    RotationAnimation on rotation {
                        running: s.preparing && s.animating
                        loops: Animation.Infinite
                        from: 0
                        to: 360
                        duration: 1100
                    }
                }
            }

            // Barras de nível, alimentadas pelo áudio real, numa faixa de
            // altura fixa (a faixa não muda de tamanho a cada nível, então
            // nada se desloca meio pixel).
            Row {
                anchors.verticalCenter: parent.verticalCenter
                height: s.even(30)
                spacing: s.px(3)
                visible: s.listening

                Repeater {
                    model: 18
                    Rectangle {
                        id: bar
                        required property int index
                        // Mais alta no meio: o conjunto parece uma onda.
                        readonly property real centre: 1.0 - Math.abs(index - 8.5) / 11.0
                        /// Alvo sorteado a cada passo, enquanto anima (na escala 1).
                        property real noisy: 4
                        /// Parada (miniatura da galeria): um desenho fixo do nível.
                        readonly property real still: 4 + s.level * 26 * centre * (0.72 + 0.28 * Math.abs(Math.sin(index * 1.7)))

                        width: s.px(3)
                        radius: width / 2
                        color: s.tone
                        opacity: s.dark ? 0.85 : 0.92
                        anchors.verticalCenter: parent.verticalCenter
                        height: s.even(s.animating ? noisy : still)

                        Behavior on height {
                            NumberAnimation { duration: 90; easing.type: Easing.OutQuad }
                        }

                        // Cada barra tem seu próprio relógio, deslocado no
                        // tempo, para o conjunto parecer uma onda e não um bloco.
                        Timer {
                            interval: 55 + bar.index * 4
                            running: s.listening && s.animating
                            repeat: true
                            onTriggered: {
                                const noise = 0.65 + Math.random() * 0.35
                                bar.noisy = 4 + s.level * 26 * bar.centre * noise
                            }
                        }
                        onVisibleChanged: if (!visible) noisy = 4
                    }
                }
            }

            // Pontinhos de "transcrevendo".
            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: s.px(5)
                visible: s.working
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        width: s.px(6)
                        height: width
                        radius: width / 2
                        color: s.tone
                        anchors.verticalCenter: parent.verticalCenter
                        SequentialAnimation on opacity {
                            running: s.working && s.animating
                            loops: Animation.Infinite
                            PauseAnimation { duration: index * 150 }
                            NumberAnimation { to: 0.25; duration: 380 }
                            NumberAnimation { to: 1.0; duration: 380 }
                            PauseAnimation { duration: (2 - index) * 150 }
                        }
                    }
                }
            }

            // Aviso neutro: "i" num círculo, sem a cor de erro.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: s.notice
                width: s.px(18)
                height: width
                radius: width / 2
                color: "transparent"
                border.color: s.tone
                border.width: 1.5 * s.unit
                Text {
                    anchors.centerIn: parent
                    text: "i"
                    color: s.tone
                    font.pixelSize: s.px(12)
                    font.bold: true
                }
            }

            // Marca de concluído.
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: s.success
                text: "✓"
                color: s.tone
                font.pixelSize: s.px(20)
                font.bold: true
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: s.label
                color: s.error ? Tokens.inkError(s.dark) : Tokens.ink(s.dark)
                font.pixelSize: s.px(13)
                font.family: "Noto Sans"
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                // Mensagem de erro pode ser longa; elide em vez de esticar a
                // cápsula pela tela toda.
                elide: Text.ElideRight
                width: Math.min(implicitWidth, capsule.width - s.px(120))
            }
        }
    }
}
