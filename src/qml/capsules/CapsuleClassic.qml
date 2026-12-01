import QtQuick
import org.kde.kirigami as Kirigami

/*
 * Clássica: a cápsula de sempre (a única até a 0.3.1) e o padrão. Pílula
 * escura, ponto que pulsa, 18 barras de nível e pontinhos enquanto trabalha.
 *
 * Mesmas medidas, cores e tempos da cápsula antiga. Só a sombra mudou de
 * técnica: antes um MultiEffect copiava a cápsula inteira (com o texto) para
 * uma textura, que ficaria borrada no tamanho Grande; agora a sombra é do
 * ShadowedRectangle, e o texto é desenhado uma vez, nítido. A cópia antiga
 * desenhava o corpo duas vezes (0,92 sobre 0,92): a opacidade daqui (0,99)
 * reproduz o resultado. A borda já vem misturada com o corpo porque o
 * ShadowedRectangle pinta a borda sobre a sombra, não sobre o corpo: com o
 * branco translúcido de antes, o papel de parede claro vazava num anel claro.
 */
CapsuleStyle {
    id: s

    implicitWidth: 324
    implicitHeight: 60

    Kirigami.ShadowedRectangle {
        id: capsule
        anchors.fill: parent
        radius: height / 2
        color: Qt.rgba(0.13, 0.13, 0.15, 0.99)
        border.color: Qt.rgba(0.225, 0.225, 0.243, 0.99)
        border.width: 1
        shadow.size: 14
        shadow.yOffset: 3
        shadow.color: Qt.rgba(0, 0, 0, 0.45)

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.92
        Behavior on opacity { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutBack } }

        Row {
            anchors.centerIn: parent
            spacing: 12

            // Ponto de gravação: pulsa enquanto grava, fica parado no resto.
            Rectangle {
                id: dot
                anchors.verticalCenter: parent.verticalCenter
                width: 11
                height: 11
                radius: 5.5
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
                    width: 20
                    height: 20
                    radius: 10
                    color: "transparent"
                    border.color: s.tone
                    border.width: 1.5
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

            // Barras de nível, alimentadas pelo áudio real.
            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 3
                visible: s.listening

                Repeater {
                    model: 18
                    Rectangle {
                        id: bar
                        required property int index
                        // Mais alta no meio: o conjunto parece uma onda.
                        readonly property real centre: 1.0 - Math.abs(index - 8.5) / 11.0
                        /// Alvo sorteado a cada passo, enquanto anima.
                        property real noisy: 4
                        /// Parada (miniatura da galeria): um desenho fixo do nível.
                        readonly property real still: 4 + s.level * 26 * centre * (0.72 + 0.28 * Math.abs(Math.sin(index * 1.7)))

                        width: 3
                        radius: 1.5
                        color: s.tone
                        opacity: 0.85
                        anchors.verticalCenter: parent.verticalCenter
                        height: s.animating ? noisy : still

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
                spacing: 5
                visible: s.working
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        width: 6
                        height: 6
                        radius: 3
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
                width: 18
                height: 18
                radius: 9
                color: "transparent"
                border.color: s.tone
                border.width: 1.5
                Text {
                    anchors.centerIn: parent
                    text: "i"
                    color: s.tone
                    font.pixelSize: 12
                    font.bold: true
                }
            }

            // Marca de concluído.
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: s.success
                text: "✓"
                color: s.tone
                font.pixelSize: 20
                font.bold: true
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: s.label
                color: s.error ? "#ffb4b4" : "#f2f2f4"
                font.pixelSize: 13
                font.family: "Noto Sans"
                // Mensagem de erro pode ser longa; elide em vez de esticar a
                // cápsula pela tela toda.
                elide: Text.ElideRight
                width: Math.min(implicitWidth, capsule.width - 120)
            }
        }
    }
}
