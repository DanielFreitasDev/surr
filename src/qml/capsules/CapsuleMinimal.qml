import QtQuick
import QtQuick.Shapes
import "CapsuleTokens.js" as Tokens

/*
 * Mínima: só o essencial, quase invisível. Uma pílula pequena de vidro com
 * borda de um pixel, um ponto e o tempo. O ponto tem uma aura que cresce de
 * leve com a voz: é o único sinal de que o microfone ouve.
 *
 *   gravando     ~104 × 30  ponto com aura + tempo (algarismos tabulares)
 *   preparando   o texto    anel vazado que respira + "Preparando…"
 *   trabalhando  o texto    o ponto vira um arco pequeno que gira
 *   pronto       o texto    visto pequeno que se desenha
 *   erro/aviso   até 320    "!" ou "i" num anel fino + a mensagem (elide)
 *
 * Escura: o vidro escuro de sempre (76 %). Clara: vidro branco fosco, com o
 * mesmo branco-violeta do corpo claro da cápsula (CapsuleTokens.body), que
 * some num papel de parede claro e deixa a borda desenhar a pílula; tinta do
 * texto da janela.
 *
 * O corpo é translúcido, então o contraste se mede no corpo já composto
 * sobre o papel de parede mais desfavorável: o vidro escuro sobre branco
 * (#474748) e o claro sobre preto (#d8d7db). O claro precisa de 86 %: a 76 %
 * (o mesmo peso do escuro), o texto de apoio caía a 3,9:1 sobre o azul-noite
 * do laboratório. O ponto e os sinais de estado passam por legible(), que
 * move só a luminosidade até 3:1 sobre esse corpo composto.
 *
 * A pílula só cresce o necessário para o texto, com uma curva rápida e sem
 * mola: aqui o movimento é preciso, não brincalhão (por isso ela aparece com
 * a subida da tabela comum, sem o exagero do pop). O conteúdo troca com fade
 * cruzado. Medidas por px(). Nada de MultiEffect: forma, gradiente e cor
 * chapada aparecem iguais no renderizador por software.
 */
CapsuleStyle {
    id: s

    designWidth: 320
    designHeight: 32
    scalesItself: true

    // ---- Medidas e cores ----------------------------------------------------
    readonly property int maxWidth: s.px(320)
    readonly property int pad: s.px(14)

    /// A opacidade do vidro (veja o cabeçalho: 86 % no claro, pelo contraste).
    readonly property real glass: s.dark ? 0.76 : 0.86
    readonly property color bodyColor: s.dark ? Qt.rgba(0.05, 0.05, 0.06, s.glass) : Qt.rgba(0.984, 0.98, 1, s.glass)
    /// A borda tem o mesmo alfa do corpo, só mais clara (escuro) ou mais
    /// escura (claro): no papel de parede de mesmo tom ela não vira um anel
    /// lavado, e no oposto desenha o contorno com precisão.
    readonly property color edgeColor: s.dark ? Qt.rgba(0.34, 0.34, 0.38, s.glass) : Qt.rgba(0.80, 0.788, 0.863, s.glass)
    // Sobre o corpo composto no papel de parede mais desfavorável: escuro
    // 7,9:1 e 4,8:1; claro 12,0:1 e 4,7:1.
    readonly property color ink: s.dark ? "#ececf0" : Tokens.ink(false)
    readonly property color inkSoft: s.dark ? "#b9b9c2" : Tokens.inkSoft(false)
    /// Erro: escuro 6,6:1. Claro: o vermelho da janela (#c0283c) dava 4,0:1
    /// sobre o vidro composto no preto; este, o mesmo matiz mais fundo, 5,2:1.
    readonly property color inkError: s.dark ? "#ffcdc9" : "#a51d31"

    /// O corpo como ele fica sobre o papel de parede mais desfavorável
    /// (escuro sobre branco, claro sobre preto), em sRGB: é assim que o
    /// compositor mistura.
    readonly property var worstBody: {
        const back = s.dark ? 1 : 0
        const a = s.glass
        return [s.bodyColor.r * a + back * (1 - a), s.bodyColor.g * a + back * (1 - a),
                s.bodyColor.b * a + back * (1 - a)]
    }
    /// A cor de uma forma de estado (ponto, arco, visto, sinal) que lê a
    /// 3:1 sobre o vidro em qualquer papel de parede: o mesmo matiz, com a
    /// luminosidade (OKLCH) movida só o necessário, como Tokens.adapt faz
    /// contra o corpo opaco. O vermelho padrão no escuro sai de 2,4:1 para
    /// 3:1 sobre o vidro no branco (um pouco mais claro); no claro, escurece.
    function legible(c) {
        const minimum = 3.0
        const rgb = Tokens.toRgb(c)
        const bodyLum = Tokens.luminance(s.worstBody)
        if (Tokens.contrast(Tokens.luminance(rgb), bodyLum) >= minimum) {
            return c
        }
        const lch = Tokens.rgbToOklch(rgb)
        let L = lch[0]
        for (let i = 0; i < 100; ++i) {
            L += s.dark ? 0.01 : -0.01
            if (L <= 0.05 || L >= 0.98) {
                break
            }
            const out = Tokens.oklchToRgb(L, lch[1], lch[2])
            if (Tokens.contrast(Tokens.luminance(out), bodyLum) >= minimum) {
                return Tokens.hex(out)
            }
        }
        return s.dark ? "#ffffff" : "#000000"
    }
    readonly property color dotColor: s.legible(s.accent)

    readonly property int targetWidth: Math.round(
        s.recording ? Math.max(s.px(104), recRow.implicitWidth + 2 * s.pad + s.px(4))
        : s.preparing ? prepRow.implicitWidth + 2 * s.pad
        : s.working ? workRow.implicitWidth + 2 * s.pad
        : s.success ? doneRow.implicitWidth + 2 * s.pad + s.px(2)
        : (s.error || s.notice) ? Math.min(s.maxWidth, alertRow.implicitWidth + 2 * s.pad)
        : s.px(84))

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
        // Altura par: o conteúdo centrado fica simétrico em volta do meio.
        height: s.even(30)
        property real bodyWidth: s.targetWidth
        Behavior on bodyWidth { NumberAnimation { duration: Tokens.motion.morph; easing.type: Easing.OutCubic } }
        width: bodyWidth

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.94
        Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }
        transform: Translate {
            y: s.shown ? 0 : 3 * s.unit
            Behavior on y { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }
        }

        // O vidro e a borda de 1 px físico (não escala: é um fio).
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: s.bodyColor
            border.width: 1
            border.color: s.edgeColor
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: recRow
                anchors.centerIn: parent
                spacing: s.px(8)

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(7)
                    height: width
                    // Aura: gradiente que zera no círculo inscrito do
                    // quadrado (nunca mostra borda); cresce com o nível. No
                    // claro, mais leve: sobre o branco, luz vira mancha.
                    Shape {
                        id: aura
                        readonly property real d: s.px(24)
                        anchors.centerIn: parent
                        width: d
                        height: d
                        preferredRendererType: Shape.CurveRenderer
                        opacity: (s.dark ? 0.25 : 0.18) + s.shownLevel * (s.dark ? 0.6 : 0.42)
                        scale: 0.5 + s.shownLevel * 0.6
                        ShapePath {
                            strokeColor: "transparent"
                            fillGradient: RadialGradient {
                                centerX: aura.d / 2
                                centerY: aura.d / 2
                                focalX: centerX
                                focalY: centerY
                                centerRadius: aura.d / 2
                                GradientStop { position: 0; color: Qt.alpha(s.dotColor, 0.7) }
                                GradientStop { position: 0.4; color: Qt.alpha(s.dotColor, 0.25) }
                                GradientStop { position: 1; color: Qt.alpha(s.dotColor, 0) }
                            }
                            PathRectangle { width: aura.d; height: aura.d }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: s.dotColor
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: recPane.text
                    color: s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.2 * s.unit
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: prepRow
                anchors.centerIn: parent
                spacing: s.px(8)

                Rectangle {
                    id: ring
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(7)
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: s.dotColor
                    border.width: 1.3 * s.unit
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
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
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
            /// Escuro: o tom clareado, como sempre; claro: o tom pleno. Os
            /// dois passam por legible() contra o vidro composto.
            readonly property color ink: s.legible(s.dark ? Qt.lighter(tint, 1.2) : tint)

            anchors.fill: parent
            opacity: on ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: workRow
                anchors.centerIn: parent
                spacing: s.px(8)

                Shape {
                    id: spinner
                    readonly property real r: spinner.width * 0.4
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(10)
                    height: width
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: Qt.alpha(workPane.tint, 0.22)
                        strokeWidth: 1.5 * s.unit
                        fillColor: "transparent"
                        PathAngleArc {
                            centerX: spinner.width / 2
                            centerY: spinner.width / 2
                            radiusX: spinner.r
                            radiusY: spinner.r
                            startAngle: 0
                            sweepAngle: 360
                        }
                    }
                    ShapePath {
                        strokeColor: workPane.ink
                        strokeWidth: 1.5 * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: spinner.width / 2
                            centerY: spinner.width / 2
                            radiusX: spinner.r
                            radiusY: spinner.r
                            startAngle: s.arcAngle
                            sweepAngle: 110
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: workPane.text
                    color: s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }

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
                NumberAnimation { target: donePane; property: "draw"; to: 1; duration: Tokens.motion.rise; easing.type: Easing.OutCubic }
            }

            Row {
                id: doneRow
                anchors.centerIn: parent
                spacing: s.px(7)

                // Shapes não tem "trim" de traço: o fim anda pelo caminho.
                // O desenho foi feito em 11 × 10; kx e ky o levam ao tamanho
                // inteiro de agora.
                Shape {
                    id: check
                    readonly property real kx: check.width / 11
                    readonly property real ky: check.height / 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(11)
                    height: s.px(10)
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        id: tick
                        readonly property real l1: Math.hypot(3, 3)
                        readonly property real l2: Math.hypot(6, 6.4)
                        readonly property real run: donePane.draw * (l1 + l2)
                        readonly property real k1: Math.min(1, run / l1)
                        readonly property real k2: Math.max(0, (run - l1) / l2)
                        strokeColor: s.legible(s.dark ? Qt.lighter(s.tone, 1.25) : s.tone)
                        strokeWidth: 1.6 * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 1.2 * check.kx
                        startY: 5.2 * check.ky
                        PathLine { x: (1.2 + 3 * tick.k1) * check.kx; y: (5.2 + 3 * tick.k1) * check.ky }
                        PathLine { x: (4.2 + 6 * tick.k2) * check.kx; y: (8.2 - 6.4 * tick.k2) * check.ky }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: donePane.text
                    color: s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }

            Row {
                id: alertRow
                anchors.centerIn: parent
                spacing: s.px(7)

                // O sinal é feito de formas, não de fonte: centro exato
                // e nítido em qualquer tamanho. O anel tem lado par, para o
                // centro cair entre dois pixels nos dois eixos; o traço do
                // sinal fica fracionário, como o de um glifo (1,4 px num anel
                // de 12 não cabe inteiro sem engordar).
                Item {
                    id: sign
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.even(12)
                    height: width
                    readonly property real k: width / 12
                    readonly property color glyph: s.legible(s.dark ? Qt.lighter(alertPane.tint, 1.25) : alertPane.tint)
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: "transparent"
                        border.color: sign.glyph
                        border.width: 1.2 * s.unit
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
                            PathRectangle {
                                x: sign.width / 2 - 0.7 * sign.k
                                y: (alertPane.isError ? 2.4 : 5.2) * sign.k
                                width: 1.4 * sign.k
                                height: (alertPane.isError ? 4.4 : 4.2) * sign.k
                                radius: 0.7 * sign.k
                            }
                            PathRectangle {
                                x: sign.width / 2 - 0.7 * sign.k
                                y: (alertPane.isError ? 8.2 : 2.4) * sign.k
                                width: 1.4 * sign.k
                                height: 1.4 * sign.k
                                radius: 0.7 * sign.k
                            }
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: alertPane.text
                    color: alertPane.isError ? s.inkError : s.ink
                    font.pixelSize: s.px(12)
                    font.weight: Font.Medium
                    font.letterSpacing: 0.1 * s.unit
                    // Mensagem longa elide: a pílula para em 320.
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, s.maxWidth - 2 * s.pad - sign.width - alertRow.spacing)
                }
            }
        }
    }
}
