import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Vidro claro: pílula branca e fosca, feita para papéis de parede claros.
 * Corpo branco translúcido com gradiente vertical (o alto pega mais luz),
 * filete interno branco que desenha a espessura do vidro, contorno opaco
 * finíssimo e sombra grande, suave e de alfa baixo — o jeito dos painéis
 * claros do macOS e do Windows 11, sem o desfoque (que a cápsula não tem).
 *
 * À esquerda, um selo conta o estado: ponto com halo gravando, arco girando
 * preparando, três pontos que quicam trabalhando, visto, "!" e "i" em selos
 * de cor suave no fim. No meio, barras em cápsula num gradiente da cor
 * escolhida até um tom mais claro; à direita, o tempo em algarismos
 * tabulares.
 *
 * Clara: o vidro branco de sempre (é o tema dele). Escura: "vidro fumê", a
 * releitura do mesmo material numa luz baixa: vidro escuro translúcido (93 %,
 * o corpo segura o contraste em qualquer papel de parede), o mesmo fosco, a
 * mesma linha de luz no topo e o mesmo filete da espessura, agora em branco
 * baixo, e tinta clara. Não é o claro invertido: a luz continua vindo de
 * cima, e o que era sombra grande vira contato curto (no escuro a sombra
 * quase some; quem separa é o filete).
 *
 * Grade de pixels: toda medida passa por px(); as barras ao vivo têm altura
 * contínua (seguem a voz a cada quadro) e, paradas, ficam na grade.
 *
 * Tudo é forma, gradiente de Shapes ou o ShadowedRectangle: aparece igual no
 * renderizador por software, sem MultiEffect, e o texto nunca vai a textura.
 */
CapsuleStyle {
    id: s

    designWidth: 330
    designHeight: 60

    // ---- Paleta -----------------------------------------------------------
    /// O vidro. Claro: 91 % de branco (era 87 %; sobre papel de parede escuro
    /// #0f1d33 o texto de erro caía a 4,2:1, e a 91 % fica em 4,6:1; mais
    /// que isso some o ar de vidro). Escuro: fumê a 93 %, que sobre papel
    /// branco ainda deixa o corpo em #282730 (texto 13:1).
    readonly property color glassColor: s.dark ? Qt.rgba(0.094, 0.090, 0.129, 0.93)
                                               : Qt.rgba(0.972, 0.970, 0.988, 0.91)
    /// O corpo no pior papel de parede (medido: o vidro composto sobre
    /// #0f1d33 no claro e sobre #ffffff no escuro). Contra ele se garante o
    /// contraste do que o estilo deriva da cor escolhida.
    readonly property color worstBody: s.dark ? "#282730" : "#e3e4ea"
    /// Contorno opaco, já misturado (o ShadowedRectangle o pinta sobre a
    /// sombra, e translúcido deixaria o papel de parede vazar num anel).
    readonly property color rimEdge: s.dark ? "#3b3946" : "#d6d3e4"
    /// A cor escolhida como forma (ponto, arco, barras): a 3:1 sobre o pior
    /// corpo. O acento do tema é medido contra o corpo sólido (#212126); o
    /// fumê sobre papel branco é um pouco mais claro, e o violeta do estilo
    /// cairia a 2,99:1 (sai #6f57fc, 3,1:1). No claro sai igual.
    readonly property color mark: s.atLeast(s.accent, s.worstBody, 3.0)
    /// A ponta clara do gradiente das barras: a cor escolhida, mais clara e
    /// menos saturada (para não virar néon), mas ainda a 3:1 sobre o pior
    /// corpo. A mistura de antes (48 % de branco) dava 2,2:1 no claro.
    readonly property color accentLight: s.atLeast(Styles.mix(s.mark, "#ffffff", 0.48), s.worstBody, 3.0)
    /// O tom do estado como forma sobre o corpo (os pontos de trabalhando):
    /// a 3:1 sobre o pior corpo, como a cor escolhida.
    readonly property color toneMark: s.atLeast(s.tone, s.worstBody, 3.0)
    /// O fundo do selo (o vidro com o tom por cima, 14 % no claro e 16 % no
    /// escuro) no pior papel, e o tom a 3:1 sobre ele: o visto e o sinal do
    /// erro e do aviso. O âmbar do aviso no claro (3,2:1 sobre o corpo
    /// sólido) caía a 2,69:1 sobre o selo no papel preto, na GPU
    /// (tst_contraste.qml); os outros tons já passam e saem iguais.
    readonly property color sealWorst: Styles.mix(s.worstBody, s.tone, s.dark ? 0.16 : 0.14)
    readonly property color toneOnSeal: s.atLeast(s.tone, s.sealWorst, 3.0)
    /// Legenda por fase: erro e aviso nos tons de texto da janela.
    readonly property color captionColor: s.error ? Tokens.inkError(s.dark)
                                                  : (s.notice ? Tokens.inkNotice(s.dark) : Tokens.ink(s.dark))

    /// A cor `c` com contraste `target` sobre `bg`: o mesmo matiz, a
    /// luminosidade movida só o necessário, para cima no escuro e para baixo
    /// no claro (Tokens.legibleOn).
    function atLeast(c, bg, target) {
        return Tokens.legibleOn(c, bg, target, s.dark)
    }

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: as barras não piscam entre sílabas.
    property real lv: 0
    FrameAnimation {
        running: s.animating && (s.listening || s.working)
        onTriggered: {
            s.t += frameTime
            const target = s.recording ? s.level : 0
            const k = target > s.lv ? 0.32 : 0.07
            s.lv += (target - s.lv) * k
        }
    }
    // Parada (miniatura): um instante fixo e bonito da gravação.
    readonly property real shownLevel: s.live ? lv : (s.recording ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.15

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.94
        transform: Translate {
            id: nudge
            y: s.shown ? 0 : 8 * s.unit
            Behavior on y { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: nudge; property: "x"; to: -4 * s.unit; duration: 55 }
            NumberAnimation { target: nudge; property: "x"; to: 3 * s.unit; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: -1.5 * s.unit; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: 0; duration: 80 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Sombra ambiente, em camada própria por baixo. Corpo transparente:
        // o vidro é translúcido, e um segundo corpo por baixo o deixaria
        // quase opaco. Claro: a sombra grande do vidro (18 + 4 = 22 px, dentro
        // da folga de 24 px), na tinta violeta da janela. Escuro: a ambiente
        // dos tokens, que quase some.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: s.px(s.dark ? Tokens.shadowSize(true, "ambient") : 18)
            shadow.yOffset: s.px(s.dark ? Tokens.shadowY(true, "ambient") : 4)
            shadow.color: s.dark ? Tokens.shadowColor(true, "ambient") : Qt.rgba(0.165, 0.125, 0.376, 0.16)
        }

        // Vidro, contorno e a sombra de contato (curta, um pouco mais densa:
        // assenta a pílula).
        Kirigami.ShadowedRectangle {
            id: glass
            anchors.fill: parent
            radius: height / 2
            color: s.glassColor
            border.width: 1
            border.color: s.rimEdge
            shadow.size: s.px(s.dark ? Tokens.shadowSize(true, "contact") : 6)
            shadow.yOffset: s.px(s.dark ? Tokens.shadowY(true, "contact") : 2)
            shadow.color: s.dark ? Tokens.shadowColor(true, "contact") : Qt.rgba(0.165, 0.125, 0.376, 0.10)
        }

        // Luz de cima: o alto do vidro mais claro, sumindo até o meio. No
        // fumê a mesma luz, baixa: branco forte acenderia o vidro escuro.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.10 : 0.62) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, s.dark ? 0.025 : 0.12) }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(1, 1, 1, 0) : Qt.rgba(0.93, 0.92, 0.97, 0.10) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
            }
        }

        // Filete interno: a espessura do vidro. Anel de 1 px (par-ímpar),
        // forte em cima e quase sumido embaixo, logo dentro do contorno. No
        // fumê é a linha de luz do topo que diz "isto flutua".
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
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.24 : 0.95) }
                    GradientStop { position: 0.45; color: Qt.rgba(1, 1, 1, s.dark ? 0.05 : 0.35) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, s.dark ? 0.08 : 0.55) }
                }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
                PathRectangle { x: 2; y: 2; width: rim.width - 4; height: rim.height - 4; radius: (rim.height - 4) / 2 }
            }
        }

        // ---- Selo de estado ------------------------------------------------
        Item {
            id: badge
            x: s.px(16)
            anchors.verticalCenter: parent.verticalCenter
            width: s.px(28)
            height: width

            // Halo do ponto de gravação: respira com a voz. Gradiente num
            // círculo que zera exatamente na borda dele (sem aresta).
            Shape {
                id: halo
                readonly property real d: s.px(40)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.listening
                preferredRendererType: Shape.CurveRenderer
                opacity: s.recording ? 0.45 + s.shownLevel * 0.55 : 0.3
                scale: s.recording ? 0.7 + s.shownLevel * 0.4 : 0.6
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: halo.d / 2
                        centerY: halo.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: halo.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.mark, s.dark ? 0.5 : 0.42) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.mark, s.dark ? 0.18 : 0.16) }
                        GradientStop { position: 1; color: Qt.alpha(s.mark, 0) }
                    }
                    PathRectangle { width: halo.d; height: halo.d; radius: halo.d / 2 }
                }
            }

            // Ponto: forma com gradiente (o Rectangle com gradiente sai
            // octogonal nesse tamanho no renderizador por software).
            Shape {
                id: dot
                readonly property real d: s.px(11)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.listening
                preferredRendererType: Shape.CurveRenderer
                scale: s.preparing ? 0.72 : 1
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: dot.d * 0.36
                        centerY: dot.d * 0.32
                        focalX: centerX
                        focalY: centerY
                        centerRadius: dot.d * 0.82
                        GradientStop { position: 0; color: Styles.mix(s.mark, "#ffffff", 0.35) }
                        GradientStop { position: 1; color: s.mark }
                    }
                    PathRectangle { width: dot.d; height: dot.d; radius: dot.d / 2 }
                }
            }

            // Preparando: um arco fino gira em volta do ponto.
            Shape {
                id: arc
                readonly property real d: s.px(24)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.preparing
                preferredRendererType: Shape.CurveRenderer
                RotationAnimation on rotation {
                    running: s.preparing && s.animating
                    from: 0
                    to: 360
                    duration: 950
                    loops: Animation.Infinite
                }
                ShapePath {
                    strokeColor: Qt.alpha(s.mark, 0.85)
                    strokeWidth: 1.8 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 2 * s.unit
                        radiusY: radiusX
                        startAngle: -90
                        sweepAngle: 250
                    }
                }
            }

            // Trabalhando: três pontos que quicam, um atrás do outro.
            Row {
                anchors.centerIn: parent
                spacing: s.px(3.5)
                visible: s.working
                Repeater {
                    model: 3
                    Rectangle {
                        id: hop
                        required property int index
                        width: s.px(6)
                        height: width
                        radius: width / 2
                        color: s.toneMark
                        // Cada ponto quica meio-seno, defasado do vizinho.
                        readonly property real phaseT: s.shownTime * 5.2 - index * 0.9
                        readonly property real lift: Math.max(0, Math.sin(phaseT))
                        y: -lift * 5 * s.unit
                        opacity: 0.55 + lift * 0.45
                    }
                }
            }

            // Selo do fim: disco de cor suave, com o sinal na cor forte.
            Shape {
                id: seal
                readonly property real d: s.px(26)
                /// O desenho do visto foi feito num selo de 26 px.
                readonly property real k: d / 26
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.success || s.error || s.notice
                preferredRendererType: Shape.CurveRenderer
                scale: visible ? 1 : 0.6
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                // Fio de 1 px físico, no meio do pixel.
                ShapePath {
                    strokeColor: Qt.alpha(s.tone, s.dark ? 0.36 : 0.28)
                    strokeWidth: 1
                    fillColor: Qt.alpha(s.tone, s.dark ? 0.16 : 0.14)
                    PathRectangle { x: 0.5; y: 0.5; width: seal.d - 1; height: seal.d - 1; radius: (seal.d - 1) / 2 }
                }
                // Visto desenhado (o glifo ✓ muda de fonte para fonte).
                ShapePath {
                    strokeColor: s.success ? s.toneOnSeal : "transparent"
                    strokeWidth: 2.2 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    startX: 8 * seal.k
                    startY: 13.4 * seal.k
                    PathLine { x: 11.6 * seal.k; y: 17 * seal.k }
                    PathLine { x: 18.4 * seal.k; y: 9.4 * seal.k }
                }
                Text {
                    anchors.centerIn: parent
                    visible: s.error || s.notice
                    text: s.error ? "!" : "i"
                    color: s.toneOnSeal
                    font.pixelSize: s.px(14)
                    font.weight: Font.Black
                }
            }
        }

        // ---- Barras -----------------------------------------------------------
        // 26 barras em cápsula, do tom da cor escolhida (esquerda) até o mais
        // claro (direita), espelhadas na linha do meio. Cor chapada por barra:
        // o Rectangle com gradiente sairia octogonal no software. 3 px de
        // largura e 3 de vão, como a Clássica e a Aurora (eram 3,5 px, que
        // por software caíam em 3 e 4 alternados).
        Row {
            id: bars
            x: s.px(56)
            anchors.verticalCenter: parent.verticalCenter
            height: s.even(34)
            spacing: s.px(3)
            readonly property int count: 26
            // Só gravando: preparando, o texto ocupa o lugar (as barras
            // apagadas e o "Preparando…" disputavam a mesma faixa).
            opacity: s.recording ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Repeater {
                model: bars.count
                Rectangle {
                    required property int index
                    readonly property real u: index / (bars.count - 1)
                    /// Mais alta no meio, como uma voz.
                    readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.1 + 0.8 * u)), 1.2)
                    readonly property real speech: {
                        const tt = s.shownTime
                        return 0.56 + 0.24 * Math.sin(tt * 6.0 - index * 0.42)
                                + 0.14 * Math.sin(tt * 2.4 + index * 0.27)
                                + 0.06 * Math.sin(tt * 12.5 - index * 0.8)
                    }
                    readonly property real exact: s.recording ? 3.5 + s.shownLevel * 30 * envelope * speech : 3.5
                    width: s.px(3)
                    radius: width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    // Ao vivo, contínua (degraus de pixel fariam a onda
                    // tremer); parada, na grade.
                    height: s.live && s.recording ? exact * s.unit : s.even(exact)
                    color: Styles.mix(s.mark, s.accentLight, u)
                    Behavior on height {
                        enabled: !s.live || !s.recording
                        NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic }
                    }
                }
            }
        }

        // ---- Texto --------------------------------------------------------------
        // Gravando, o tempo fica à direita, em algarismos de largura igual
        // (não treme a cada décimo); nas outras fases o texto vem para perto
        // do selo e ocupa o resto da pílula, com elide.
        Text {
            id: caption
            // Meio pixel abaixo do centro (o alinhamento óptico de antes),
            // arredondado: texto em y fracionário sai borrado.
            y: Math.round((body.height - height) / 2 + 0.5 * s.unit)
            readonly property real leftX: s.px(54)
            readonly property real rightMargin: s.px(24)
            x: s.recording ? parent.width - rightMargin - width : leftX
            // Largura fixa no tempo (alinhado à direita): depender do implicitWidth
            // dava laço de ligação na troca de fonte entre as fases.
            width: s.recording ? s.px(100) : parent.width - leftX - rightMargin
            horizontalAlignment: s.recording ? Text.AlignRight : Text.AlignLeft
            text: s.label
            color: s.preparing ? Tokens.inkSoft(s.dark) : s.captionColor
            font.pixelSize: s.px(s.recording ? 14 : 13)
            font.weight: s.recording ? Font.Medium : Font.DemiBold
            font.letterSpacing: s.recording ? 0.2 * s.unit : 0
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
