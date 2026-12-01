import QtQuick
import QtQuick.Shapes

/*
 * Mínima: só o essencial, quase invisível. Uma pílula pequena de vidro escuro
 * (70 %) com borda de um pixel, um ponto e o tempo. O ponto tem uma aura que
 * cresce de leve com a voz: é o único sinal de que o microfone ouve.
 *
 *   gravando     ~104 × 30  ponto com aura + tempo (algarismos tabulares)
 *   preparando   o texto    anel vazado que respira + "Preparando…"
 *   trabalhando  o texto    o ponto vira um arco pequeno que gira
 *   pronto       o texto    visto pequeno que se desenha
 *   erro/aviso   até 320    "!" ou "i" num anel fino + a mensagem (elide)
 *
 * A pílula só cresce o necessário para o texto, com uma curva rápida e sem
 * mola: aqui o movimento é preciso, não brincalhão. O conteúdo troca com fade
 * cruzado. Nada de MultiEffect: forma, gradiente e cor chapada aparecem
 * iguais no renderizador por software.
 */
CapsuleStyle {
    id: s

    implicitWidth: 320
    implicitHeight: 32

    // ---- Medidas e cores ----------------------------------------------------
    readonly property real maxWidth: 320
    readonly property real pad: 14
    readonly property color ink: "#ececf0"
    readonly property color inkSoft: "#b9b9c2"

    readonly property real targetWidth: {
        if (s.recording) return Math.max(104, recRow.implicitWidth + 2 * s.pad + 4)
        if (s.preparing) return prepRow.implicitWidth + 2 * s.pad
        if (s.working) return workRow.implicitWidth + 2 * s.pad
        if (s.success) return doneRow.implicitWidth + 2 * s.pad + 2
        if (s.error || s.notice) return Math.min(s.maxWidth, alertRow.implicitWidth + 2 * s.pad)
        return 84
    }

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: a aura não pisca entre sílabas.
    property real lv: 0
    /// Ângulo do arco de "trabalhando", integrado: velocidade sem saltos.
    property real arcAngle: -90
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.3 : 0.07
            s.lv += (target - s.lv) * k
            if (s.working) {
                s.arcAngle = (s.arcAngle + frameTime * 300) % 360
            }
        }
    }
    // Parada (miniatura): a aura num nível fixo e representativo.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)

    // ---- A pílula -----------------------------------------------------------
    Item {
        id: pill
        anchors.centerIn: parent
        height: 30
        property real bodyWidth: s.targetWidth
        Behavior on bodyWidth { NumberAnimation { duration: 320; easing.type: Easing.OutQuint } }
        width: bodyWidth

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.94
        Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
        transform: Translate {
            y: s.shown ? 0 : 3
            Behavior on y { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
        }

        // Vidro escuro a ~75 % (a 70 %, no papel de parede claro, virava um
        // cinza lavado) e borda de um pixel. A borda tem o mesmo alfa
        // do corpo, só mais clara: no papel de parede claro ela não vira um
        // anel esbranquiçado, e no escuro desenha o contorno com precisão.
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: Qt.rgba(0.05, 0.05, 0.06, 0.76)
            border.width: 1
            border.color: Qt.rgba(0.34, 0.34, 0.38, 0.76)
        }

        // Cada painel congela o próprio texto quando sai de cena: o rótulo
        // muda junto com a fase, e o painel que some não mostra o do outro.

        // Gravando: ponto com aura + tempo.
        Item {
            id: recPane
            readonly property bool on: s.recording
            property string text: ""
            Binding on text { when: recPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }

            Row {
                id: recRow
                anchors.centerIn: parent
                spacing: 8

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 7
                    height: 7
                    // Aura: gradiente que zera no círculo inscrito do
                    // quadrado (nunca mostra borda); cresce com o nível.
                    Shape {
                        anchors.centerIn: parent
                        width: 24
                        height: 24
                        preferredRendererType: Shape.CurveRenderer
                        opacity: 0.25 + s.shownLevel * 0.6
                        scale: 0.5 + s.shownLevel * 0.6
                        ShapePath {
                            strokeColor: "transparent"
                            fillGradient: RadialGradient {
                                centerX: 12
                                centerY: 12
                                focalX: 12
                                focalY: 12
                                centerRadius: 12
                                GradientStop { position: 0; color: Qt.alpha(s.accent, 0.7) }
                                GradientStop { position: 0.4; color: Qt.alpha(s.accent, 0.25) }
                                GradientStop { position: 1; color: Qt.alpha(s.accent, 0) }
                            }
                            PathRectangle { width: 24; height: 24 }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: 3.5
                        color: s.accent
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: recPane.text
                    color: s.ink
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    font.letterSpacing: 0.2
                    // Algarismos de largura igual: o tempo não treme a cada décimo.
                    font.features: { "tnum": 1 }
                }
            }
        }

        // Preparando: anel vazado que respira (o microfone ainda não abriu).
        Item {
            id: prepPane
            readonly property bool on: s.preparing
            property string text: ""
            Binding on text { when: prepPane.on; value: s.label; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }

            Row {
                id: prepRow
                anchors.centerIn: parent
                spacing: 8

                Rectangle {
                    id: ring
                    anchors.verticalCenter: parent.verticalCenter
                    width: 7
                    height: 7
                    radius: 3.5
                    color: "transparent"
                    border.color: s.accent
                    border.width: 1.3
                    SequentialAnimation on opacity {
                        running: s.preparing && s.animating
                        loops: Animation.Infinite
                        NumberAnimation { to: 0.35; duration: 560; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1.0; duration: 560; easing.type: Easing.InOutSine }
                    }
                    Connections {
                        target: s
                        function onPreparingChanged() {
                            if (!s.preparing) {
                                ring.opacity = 1
                            }
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: prepPane.text
                    color: s.inkSoft
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1
                }
            }
        }

        // Trabalhando: o ponto vira um arco pequeno que gira.
        Item {
            id: workPane
            readonly property bool on: s.working
            property string text: ""
            property color tint: s.tone
            Binding on text { when: workPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on tint { when: workPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }

            Row {
                id: workRow
                anchors.centerIn: parent
                spacing: 8

                Shape {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 10
                    height: 10
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: Qt.alpha(workPane.tint, 0.22)
                        strokeWidth: 1.5
                        fillColor: "transparent"
                        PathAngleArc { centerX: 5; centerY: 5; radiusX: 4; radiusY: 4; startAngle: 0; sweepAngle: 360 }
                    }
                    ShapePath {
                        strokeColor: Qt.lighter(workPane.tint, 1.2)
                        strokeWidth: 1.5
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc { centerX: 5; centerY: 5; radiusX: 4; radiusY: 4; startAngle: s.arcAngle; sweepAngle: 110 }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: workPane.text
                    color: s.ink
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1
                }
            }
        }

        // Pronto: visto pequeno que se desenha.
        Item {
            id: donePane
            readonly property bool on: s.success
            property string text: ""
            Binding on text { when: donePane.on; value: s.label; restoreMode: Binding.RestoreNone }
            /// Quanto do visto já foi desenhado (0 a 1).
            property real draw: 1

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }

            onOnChanged: {
                if (on && s.live) {
                    drawIn.restart()
                } else if (on) {
                    draw = 1
                }
            }
            SequentialAnimation {
                id: drawIn
                PropertyAction { target: donePane; property: "draw"; value: 0 }
                PauseAnimation { duration: 60 }
                NumberAnimation { target: donePane; property: "draw"; to: 1; duration: 280; easing.type: Easing.OutCubic }
            }

            Row {
                id: doneRow
                anchors.centerIn: parent
                spacing: 7

                // Shapes não tem "trim" de traço: o fim anda pelo caminho.
                Shape {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 11
                    height: 10
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        id: tick
                        readonly property real l1: Math.hypot(3, 3)
                        readonly property real l2: Math.hypot(6, 6.4)
                        readonly property real run: donePane.draw * (l1 + l2)
                        readonly property real k1: Math.min(1, run / l1)
                        readonly property real k2: Math.max(0, (run - l1) / l2)
                        strokeColor: Qt.lighter(s.tone, 1.25)
                        strokeWidth: 1.6
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 1.2
                        startY: 5.2
                        PathLine { x: 1.2 + 3 * tick.k1; y: 5.2 + 3 * tick.k1 }
                        PathLine { x: 4.2 + 6 * tick.k2; y: 8.2 - 6.4 * tick.k2 }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: donePane.text
                    color: s.ink
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1
                }
            }
        }

        // Erro e aviso: "!" ou "i" num anel fino + a mensagem, que elide.
        Item {
            id: alertPane
            readonly property bool on: s.error || s.notice
            property string text: ""
            property bool isError: false
            property color tint: s.tone
            Binding on text { when: alertPane.on; value: s.label; restoreMode: Binding.RestoreNone }
            Binding on isError { when: alertPane.on; value: s.error; restoreMode: Binding.RestoreNone }
            Binding on tint { when: alertPane.on; value: s.tone; restoreMode: Binding.RestoreNone }

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }

            Row {
                id: alertRow
                anchors.centerIn: parent
                spacing: 7

                // O sinal é feito de formas, não de fonte: centro exato
                // e nítido em qualquer tamanho.
                Item {
                    id: sign
                    anchors.verticalCenter: parent.verticalCenter
                    width: 12
                    height: 12
                    readonly property color glyph: Qt.lighter(alertPane.tint, 1.25)
                    Rectangle {
                        anchors.fill: parent
                        radius: 6
                        color: "transparent"
                        border.color: sign.glyph
                        border.width: 1.2
                    }
                    // Forma, não Rectangle: no renderizador por software o
                    // Rectangle cai na grade de pixels, e o ponto colava na
                    // haste (o "i" virava um "l").
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: sign.glyph
                            PathRectangle { x: 5.3; y: alertPane.isError ? 2.4 : 5.2; width: 1.4; height: alertPane.isError ? 4.4 : 4.2; radius: 0.7 }
                            PathRectangle { x: 5.3; y: alertPane.isError ? 8.2 : 2.4; width: 1.4; height: 1.4; radius: 0.7 }
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: alertPane.text
                    color: alertPane.isError ? "#ffcdc9" : s.ink
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1
                    // Mensagem longa elide: a pílula para em 320.
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, s.maxWidth - 2 * s.pad - 12 - 7)
                }
            }
        }
    }
}
