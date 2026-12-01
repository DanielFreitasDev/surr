import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles

/*
 * Ilha: uma pílula preta, funda e compacta, como um recorte no vidro da tela.
 * Ela não tem tamanho fixo: estica e encolhe conforme o que tem a dizer, com
 * mola (um leve exagero e o assentamento), e o conteúdo troca por dentro com
 * fade cruzado.
 *
 *   preparando  ~150 × 38  ponto que emite um "ping" + "Preparando…"
 *   gravando     300 × 44  ponto com brilho · onda compacta · tempo
 *   trabalhando  o texto   arco que gira e respira + "Transcrevendo…"
 *   pronto      ~170 × 40  visto verde que se desenha + "Pronto"
 *   erro/aviso  até 460    "!" vermelho ou "i" âmbar + a mensagem (elide)
 *
 * implicitWidth é o maior formato; o corpo fica centrado e anima a própria
 * largura. Tudo é forma e cor chapada (sem MultiEffect): aparece igual no
 * renderizador por software. A sombra é do ShadowedRectangle (sem borda, que
 * ele pintaria sobre a sombra); a linha interna é um anel em gradiente
 * desenhado POR DENTRO do corpo, opaco sobre opaco, sem vazar o papel de
 * parede.
 */
CapsuleStyle {
    id: s

    implicitWidth: 460
    implicitHeight: 48

    // ---- Medidas ------------------------------------------------------------
    readonly property real maxWidth: 460
    readonly property color ink: "#f5f5f7"
    readonly property color inkSoft: "#c9c9d0"

    /// O formato de cada fase. Escondida, a ilha se recolhe enquanto some.
    readonly property real targetWidth: {
        if (s.preparing) return Math.max(150, prepPane.implicitWidth + 40)
        if (s.recording) return 300
        if (s.working) return Math.max(180, workPane.implicitWidth + 44)
        if (s.success) return Math.max(170, donePane.implicitWidth + 48)
        if (s.error || s.notice) return Math.min(s.maxWidth, Math.max(200, alertPane.implicitWidth + 44))
        return 132
    }
    readonly property real targetHeight: {
        if (s.preparing) return 38
        if (s.recording || s.error || s.notice) return 44
        if (s.working || s.success) return 40
        return 34
    }

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: a onda não pisca entre sílabas.
    property real lv: 0
    /// Arco do "trabalhando": ângulo integrado (velocidade constante sem
    /// salto) e abertura que respira.
    property real arcAngle: -90
    property real arcSweep: 220
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.35 : 0.08
            s.lv += (target - s.lv) * k
            if (s.working) {
                s.arcAngle = (s.arcAngle + frameTime * 320) % 360
                s.arcSweep = 70 + 170 * (0.5 - 0.5 * Math.cos(s.t * 3.1))
            }
        }
    }
    // Parada (miniatura): um instante bonito e fixo da onda.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3

    // ---- A ilha -------------------------------------------------------------
    Item {
        id: island
        anchors.centerIn: parent

        // Mola: com amortecimento ~0,65 a forma passa uns 6 % do alvo e
        // assenta em ~0,4 s. A SpringAnimation guarda a velocidade quando o
        // alvo muda no meio do caminho: a troca rápida de fase não dá tranco.
        property real bodyWidth: s.targetWidth
        property real bodyHeight: s.targetHeight
        Behavior on bodyWidth { SpringAnimation { spring: 4.0; damping: 0.32; epsilon: 0.2 } }
        Behavior on bodyHeight { SpringAnimation { spring: 4.2; damping: 0.36; epsilon: 0.1 } }
        width: bodyWidth
        height: bodyHeight

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.86
        Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 280; easing.type: Easing.OutBack; easing.overshoot: 1.4 } }

        transform: Translate { id: shake }
        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -6; duration: 55; easing.type: Easing.OutQuad }
            NumberAnimation { target: shake; property: "x"; to: 5; duration: 75; easing.type: Easing.InOutQuad }
            NumberAnimation { target: shake; property: "x"; to: -2.5; duration: 75; easing.type: Easing.InOutQuad }
            NumberAnimation { target: shake; property: "x"; to: 0; duration: 90; easing.type: Easing.OutQuad }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Corpo e sombra. A sombra (16 + 3 px) se apaga antes da folga de
        // 24 px: o corpo mais alto (44) fica a 2 px da borda da cápsula (48).
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "#050506"
            shadow.size: 16
            shadow.yOffset: 3
            shadow.color: Qt.rgba(0, 0, 0, 0.5)
        }

        // Linha interna finíssima, mais clara em cima (a luz vem de cima):
        // descola o preto do papel de parede escuro sem virar contorno.
        Shape {
            id: rim
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: rim.height
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.17) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.06) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0.09) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }

        // ---- Conteúdo: um painel por fase, com fade cruzado -----------------
        // Cada painel congela o próprio texto quando sai de cena: o rótulo
        // muda junto com a fase, e o painel que some não pode mostrar o texto
        // do que entra.

        // Preparando: ponto que emite um "ping" (o microfone ainda não abriu;
        // dizer "gravando" agora faria o usuário falar no vazio).
        Item {
            id: prepPane
            readonly property bool on: s.preparing
            property string text: ""
            Binding on text { when: prepPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.centerIn: parent
            implicitWidth: prepRow.implicitWidth
            implicitHeight: prepRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

            Row {
                id: prepRow
                anchors.centerIn: parent
                spacing: 9

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 8
                    height: 8
                    Rectangle {
                        id: ping
                        anchors.centerIn: parent
                        width: 8
                        height: 8
                        radius: 4
                        color: "transparent"
                        border.color: s.accent
                        border.width: 1.2
                        opacity: 0
                        ParallelAnimation {
                            running: s.preparing && s.animating
                            loops: Animation.Infinite
                            NumberAnimation { target: ping; property: "scale"; from: 1; to: 2.6; duration: 1000; easing.type: Easing.OutCubic }
                            NumberAnimation { target: ping; property: "opacity"; from: 0.8; to: 0; duration: 1000; easing.type: Easing.OutCubic }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: 4
                        color: s.accent
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: prepPane.text
                    color: s.inkSoft
                    font.pixelSize: 13
                    font.weight: Font.Medium
                }
            }
        }

        // Gravando: ponto com brilho à esquerda, onda no meio, tempo à direita.
        Item {
            id: recPane
            readonly property bool on: s.recording
            property string text: ""
            Binding on text { when: recPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.94
            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

            Item {
                id: recDot
                x: 17
                anchors.verticalCenter: parent.verticalCenter
                width: 11
                height: 11

                // Brilho: um gradiente que zera no círculo inscrito do
                // quadrado, então nunca mostra borda; cresce com a voz.
                Shape {
                    anchors.centerIn: parent
                    width: 34
                    height: 34
                    preferredRendererType: Shape.CurveRenderer
                    opacity: 0.3 + s.shownLevel * 0.7
                    scale: 0.7 + s.shownLevel * 0.4
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: 17
                            centerY: 17
                            focalX: 17
                            focalY: 17
                            centerRadius: 17
                            GradientStop { position: 0; color: Qt.alpha(s.accent, 0.6) }
                            GradientStop { position: 0.45; color: Qt.alpha(s.accent, 0.2) }
                            GradientStop { position: 1; color: Qt.alpha(s.accent, 0) }
                        }
                        PathRectangle { width: 34; height: 34 }
                    }
                }
                // Núcleo: forma, não Rectangle com gradiente (que o
                // renderizador por software desenha octogonal nesse tamanho).
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: 4
                            centerY: 3.5
                            focalX: 4
                            focalY: 3.5
                            centerRadius: 9
                            GradientStop { position: 0; color: Qt.lighter(s.accent, 1.35) }
                            GradientStop { position: 1; color: s.accent }
                        }
                        PathRectangle { width: 11; height: 11; radius: 5.5 }
                    }
                }
            }

            // Onda compacta: barras espelhadas na linha do meio, no centro.
            Row {
                id: wave
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: -4
                // Medidas inteiras: no renderizador por software as barras
                // caem na grade de pixels, e 2,5 px saíam com 2 e 3 px.
                spacing: 2
                readonly property int count: 26

                Repeater {
                    model: wave.count
                    Rectangle {
                        required property int index
                        readonly property real u: index / (wave.count - 1)
                        /// Mais alta no meio, como uma voz.
                        readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.06 + 0.88 * u)), 1.3)
                        // Ondas largas e uma fina, para textura: lê como voz.
                        readonly property real speech: {
                            const tt = s.shownTime
                            const a = Math.sin(tt * 6.4 - index * 0.42)
                            const b = Math.sin(tt * 2.9 + index * 0.27)
                            const c = Math.sin(tt * 12.1 - index * 0.77)
                            return 0.55 + 0.26 * a + 0.14 * b + 0.07 * c
                        }

                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        radius: 1.5
                        height: 3 + s.shownLevel * 28 * envelope * speech
                        // O miolo da onda clareia: a cor do usuário, com luz.
                        color: Styles.mix(s.accent, "#ffffff", 0.12 + 0.3 * envelope)
                        opacity: 0.55 + 0.45 * envelope
                    }
                }
            }

            Text {
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: recPane.text
                color: s.ink
                font.pixelSize: 14
                font.weight: Font.DemiBold
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
            }
        }

        // Trabalhando: arco que gira e abre/fecha, na cor do trabalho.
        Item {
            id: workPane
            readonly property bool on: s.working
            property string text: ""
            property color tint: s.tone
            Binding on text { when: workPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on tint { when: workPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.centerIn: parent
            implicitWidth: workRow.implicitWidth
            implicitHeight: workRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

            Row {
                id: workRow
                anchors.centerIn: parent
                spacing: 10

                Shape {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 16
                    preferredRendererType: Shape.CurveRenderer
                    // Trilho apagado: o arco corre sobre um caminho.
                    ShapePath {
                        strokeColor: Qt.alpha(workPane.tint, 0.2)
                        strokeWidth: 2
                        fillColor: "transparent"
                        PathAngleArc { centerX: 8; centerY: 8; radiusX: 6.5; radiusY: 6.5; startAngle: 0; sweepAngle: 360 }
                    }
                    ShapePath {
                        strokeColor: Qt.lighter(workPane.tint, 1.15)
                        strokeWidth: 2
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc { centerX: 8; centerY: 8; radiusX: 6.5; radiusY: 6.5; startAngle: s.arcAngle; sweepAngle: s.arcSweep }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: workPane.text
                    color: s.ink
                    font.pixelSize: 13
                    font.weight: Font.Medium
                }
            }
        }

        // Pronto: o visto se desenha dentro de um círculo verde que salta.
        Item {
            id: donePane
            readonly property bool on: s.success
            property string text: ""
            Binding on text { when: donePane.on; value: s.label; restoreMode: Binding.RestoreNone }
            /// Quanto do visto já foi desenhado (0 a 1).
            property real draw: 1

            anchors.centerIn: parent
            implicitWidth: doneRow.implicitWidth
            implicitHeight: doneRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

            onOnChanged: {
                if (on && s.live) {
                    doneIn.restart()
                } else if (on) {
                    draw = 1
                    badge.scale = 1
                }
            }
            SequentialAnimation {
                id: doneIn
                ScriptAction { script: { donePane.draw = 0; badge.scale = 0.4 } }
                NumberAnimation { target: badge; property: "scale"; to: 1; duration: 300; easing.type: Easing.OutBack; easing.overshoot: 2.2 }
                NumberAnimation { target: donePane; property: "draw"; to: 1; duration: 240; easing.type: Easing.OutCubic }
            }

            Row {
                id: doneRow
                anchors.centerIn: parent
                spacing: 9

                Shape {
                    id: badge
                    anchors.verticalCenter: parent.verticalCenter
                    width: 20
                    height: 20
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillColor: Qt.alpha("#4cd07d", 0.22)
                        PathRectangle { width: 20; height: 20; radius: 10 }
                    }
                    // O visto em dois traços; o fim anda pelo caminho
                    // conforme `draw` (Shapes não tem "trim" de traço).
                    ShapePath {
                        id: tick
                        readonly property real l1: Math.hypot(3.2, 3.2)
                        readonly property real l2: Math.hypot(5.6, 6.2)
                        readonly property real run: donePane.draw * (l1 + l2)
                        readonly property real k1: Math.min(1, run / l1)
                        readonly property real k2: Math.max(0, (run - l1) / l2)
                        strokeColor: "#5ee08f"
                        strokeWidth: 2.2
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 5.8
                        startY: 10.4
                        PathLine { x: 5.8 + 3.2 * tick.k1; y: 10.4 + 3.2 * tick.k1 }
                        PathLine { x: 9 + 5.6 * tick.k2; y: 13.6 - 6.2 * tick.k2 }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: donePane.text
                    color: s.ink
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }
            }
        }

        // Erro e aviso: selo tingido com "!" ou "i" e a mensagem, que elide.
        Item {
            id: alertPane
            readonly property bool on: s.error || s.notice
            property string text: ""
            property bool isError: false
            property color tint: s.tone
            Binding on text { when: alertPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on isError { when: alertPane.on; value: s.error; restoreMode: Binding.RestoreNone }
            Binding on tint { when: alertPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.centerIn: parent
            implicitWidth: alertRow.implicitWidth
            implicitHeight: alertRow.implicitHeight
            opacity: on ? 1 : 0
            scale: on ? 1 : 0.92
            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

            Row {
                id: alertRow
                anchors.centerIn: parent
                spacing: 10

                // O sinal é desenhado com retângulos, não com fonte: fica no
                // centro exato do selo e nítido em qualquer tamanho.
                Item {
                    id: sign
                    anchors.verticalCenter: parent.verticalCenter
                    width: 20
                    height: 20
                    readonly property color glyph: Qt.lighter(alertPane.tint, alertPane.isError ? 1.3 : 1.2)
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: Qt.alpha(alertPane.tint, 0.24)
                            PathRectangle { width: 20; height: 20; radius: 10 }
                        }
                    }
                    // "!": haste em cima, ponto embaixo; "i": o contrário.
                    // Forma, não Rectangle: no renderizador por software o
                    // Rectangle cai na grade de pixels e perde o desenho.
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: sign.glyph
                            PathRectangle { x: 9; y: alertPane.isError ? 4.6 : 8.6; width: 2; height: 6.8; radius: 1 }
                            PathRectangle { x: 9; y: alertPane.isError ? 13.2 : 4.4; width: 2; height: 2.2; radius: 1 }
                        }
                    }
                }
                Text {
                    id: alertText
                    anchors.verticalCenter: parent.verticalCenter
                    text: alertPane.text
                    color: alertPane.isError ? "#ffd2ce" : s.ink
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    // Mensagem longa elide: a ilha para em 460 e o texto
                    // cabe no que sobra (margens e selo).
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, s.maxWidth - 44 - 20 - 10)
                }
            }
        }
    }
}
