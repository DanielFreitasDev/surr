import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Ilha: uma pílula funda e compacta, como um recorte no vidro da tela.
 * Ela não tem tamanho fixo: estica e encolhe conforme o que tem a dizer, com
 * mola (um leve exagero e o assentamento), e o conteúdo troca por dentro com
 * fade cruzado.
 *
 *   preparando  ~150 × 38  ponto que emite um "ping" + "Preparando…"
 *   gravando     300 × 44  ponto com brilho · onda compacta · tempo
 *   trabalhando  o texto   arco que gira e respira + "Transcrevendo…"
 *   pronto      ~170 × 40  visto que se desenha + "Pronto"
 *   erro/aviso  até 460    "!" ou "i" num selo tingido + a mensagem (elide)
 *
 * Escura: a ilha preta de sempre, com a linha interna de vidro (mais clara em
 * cima) e a sombra em duas camadas tingidas (CapsuleTokens.js). Clara:
 * "porcelana", uma ilha branco-marfim levemente quente. O brilho do vidro
 * preto vira um esmalte sutil (mais claro em cima, um tom abaixo embaixo) e a
 * linha interna vira um fio quente, mais firme embaixo: é ele que separa a
 * ilha de um papel de parede branco quando não há sombra (software). A tinta
 * é a do texto da janela, e os tons de estado são os da janela no claro.
 * A mesma mola nos dois temas.
 *
 * designWidth é o maior formato; o corpo fica centrado e anima a própria
 * largura. Toda medida passa por px(); as alturas do corpo são pares, para o
 * conteúdo centrado cair na grade. Tudo é forma e cor chapada (sem
 * MultiEffect): aparece igual no renderizador por software. A sombra é do
 * ShadowedRectangle (sem borda, que ele pintaria sobre a sombra); a linha
 * interna é um anel em gradiente desenhado POR DENTRO do corpo, opaco sobre
 * opaco, sem vazar o papel de parede.
 */
CapsuleStyle {
    id: s

    designWidth: 460
    designHeight: 48
    scalesItself: true

    // ---- Medidas e cores ----------------------------------------------------
    readonly property int maxWidth: s.px(460)
    /// O corpo. Claro: marfim quente (#faf9f6), não o branco-violeta da
    /// Clássica: a Ilha é um objeto, não uma superfície da janela.
    readonly property color bodyColor: s.dark ? "#050506" : "#faf9f6"
    // Escuro 18,7:1 e 12,4:1 sobre o preto; claro 16,4:1 e 6,4:1 sobre o marfim.
    readonly property color ink: s.dark ? "#f5f5f7" : Tokens.ink(false)
    readonly property color inkSoft: s.dark ? "#c9c9d0" : Tokens.inkSoft(false)
    /// Erro: escuro 14,9:1; claro 5,5:1.
    readonly property color inkError: s.dark ? "#ffd2ce" : Tokens.inkError(false)

    /// O formato de cada fase, em pixels inteiros. Escondida, a ilha se
    /// recolhe enquanto some.
    readonly property int targetWidth: Math.round(
        s.preparing ? Math.max(s.px(150), prepPane.implicitWidth + s.px(40))
        : s.recording ? s.px(300)
        : s.working ? Math.max(s.px(180), workPane.implicitWidth + s.px(44))
        : s.success ? Math.max(s.px(170), donePane.implicitWidth + s.px(48))
        : (s.error || s.notice) ? Math.min(s.maxWidth, Math.max(s.px(200), alertPane.implicitWidth + s.px(44)))
        : s.px(132))
    /// Alturas pares: o conteúdo centrado fica simétrico em volta do meio.
    readonly property int targetHeight: {
        if (s.preparing) return s.even(38)
        if (s.recording || s.error || s.notice) return s.even(44)
        if (s.working || s.success) return s.even(40)
        return s.even(34)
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
        // É a identidade do estilo ("estica e encolhe"), por isso fica fora
        // da tabela de movimento comum (Tokens.motion). A mola não depende da
        // escala: o deslocamento cresce com `unit`, o tempo é o mesmo.
        property real bodyWidth: s.targetWidth
        property real bodyHeight: s.targetHeight
        Behavior on bodyWidth { SpringAnimation { spring: 4.0; damping: 0.32; epsilon: 0.2 } }
        Behavior on bodyHeight { SpringAnimation { spring: 4.2; damping: 0.36; epsilon: 0.1 } }
        width: bodyWidth
        height: bodyHeight

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.86
        Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: Tokens.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        transform: Translate { id: shake }
        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -6 * s.unit; duration: 55; easing.type: Easing.OutQuad }
            NumberAnimation { target: shake; property: "x"; to: 5 * s.unit; duration: 75; easing.type: Easing.InOutQuad }
            NumberAnimation { target: shake; property: "x"; to: -2.5 * s.unit; duration: 75; easing.type: Easing.InOutQuad }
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

        // Sombra em duas camadas, uma luz só, de cima: dois corpos opacos
        // empilhados, o de baixo com a ambiente (larga e leve), o de cima com
        // a de contato (curta e firme). Antes era uma só, preta (16 + 3 px).
        // A maior (5 + 16 px) se apaga antes da folga de 24 px: o corpo mais
        // alto (44) fica a 2 px da borda da cápsula (48). Só existe com GPU.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: s.bodyColor
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: s.bodyColor
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }

        // Claro: o esmalte da porcelana. Um tom mais claro em cima e um
        // abaixo embaixo (a luz vem de cima); no escuro o preto é chapado.
        Shape {
            id: glaze
            anchors.fill: parent
            visible: !s.dark
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: glaze.height
                    GradientStop { position: 0; color: "#fefdfb" }
                    GradientStop { position: 0.55; color: "#faf9f6" }
                    GradientStop { position: 1; color: "#f3f1ec" }
                }
                PathRectangle { width: glaze.width; height: glaze.height; radius: glaze.height / 2 }
            }
        }

        // Linha interna de 1 px físico (não escala: é um fio). Escuro: luz
        // branca, mais clara em cima, que descola o preto do papel de parede
        // escuro sem virar contorno. Claro: um fio marfim-escuro, mais firme
        // embaixo (a sombra própria da porcelana), que separa a ilha de um
        // papel de parede branco.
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
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(1, 1, 1, 0.17) : Qt.rgba(0.29, 0.24, 0.18, 0.15) }
                    GradientStop { position: 0.5; color: s.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0.29, 0.24, 0.18, 0.17) }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0.29, 0.24, 0.18, 0.26) }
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }

            Row {
                id: prepRow
                anchors.centerIn: parent
                spacing: s.px(9)

                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(8)
                    height: width
                    Rectangle {
                        id: ping
                        anchors.centerIn: parent
                        width: parent.width
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.color: s.accent
                        border.width: 1.2 * s.unit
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
                        radius: width / 2
                        color: s.accent
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: prepPane.text
                    color: s.inkSoft
                    font.pixelSize: s.px(13)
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }

            Item {
                id: recDot
                x: s.px(17)
                anchors.verticalCenter: parent.verticalCenter
                width: s.px(11)
                height: width

                // Brilho: um gradiente que zera no círculo inscrito do
                // quadrado, então nunca mostra borda; cresce com a voz. No
                // claro, mais fraco: luz sobre porcelana vira mancha rosada.
                Shape {
                    id: glow
                    readonly property real d: s.px(34)
                    anchors.centerIn: parent
                    width: d
                    height: d
                    preferredRendererType: Shape.CurveRenderer
                    opacity: (s.dark ? 0.3 : 0.22) + s.shownLevel * (s.dark ? 0.7 : 0.45)
                    scale: 0.7 + s.shownLevel * 0.4
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: glow.d / 2
                            centerY: glow.d / 2
                            focalX: centerX
                            focalY: centerY
                            centerRadius: glow.d / 2
                            GradientStop { position: 0; color: Qt.alpha(s.accent, 0.6) }
                            GradientStop { position: 0.45; color: Qt.alpha(s.accent, 0.2) }
                            GradientStop { position: 1; color: Qt.alpha(s.accent, 0) }
                        }
                        PathRectangle { width: glow.d; height: glow.d }
                    }
                }
                // Núcleo: forma, não Rectangle com gradiente (que o
                // renderizador por software desenha octogonal nesse tamanho).
                Shape {
                    id: core
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: core.width * 0.36
                            centerY: core.width * 0.32
                            focalX: centerX
                            focalY: centerY
                            centerRadius: core.width * 0.82
                            GradientStop { position: 0; color: Qt.lighter(s.accent, 1.35) }
                            GradientStop { position: 1; color: s.accent }
                        }
                        PathRectangle { width: core.width; height: core.height; radius: core.width / 2 }
                    }
                }
            }

            // Onda compacta: barras espelhadas na linha do meio, no centro,
            // numa faixa de altura fixa e par. Ao vivo a altura é contínua (a
            // onda anda a cada quadro, e degraus de pixel fariam ela tremer);
            // parada (miniatura), cada barra tem altura par, na grade.
            Row {
                id: wave
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: -s.px(4)
                height: s.even(32)
                spacing: s.px(2)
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
                        readonly property real exact: 3 + s.shownLevel * 28 * envelope * speech

                        anchors.verticalCenter: parent.verticalCenter
                        width: s.px(3)
                        radius: width / 2
                        height: s.live ? exact * s.unit : s.even(exact)
                        // Escuro: o miolo da onda clareia, a cor do usuário
                        // com luz. Claro: clarear sobre o marfim apagaria a
                        // onda (abaixo de 3:1); o miolo fica na cor plena e
                        // as pontas se apagam pela opacidade.
                        color: s.dark ? Styles.mix(s.accent, "#ffffff", 0.12 + 0.3 * envelope) : s.accent
                        opacity: 0.55 + 0.45 * envelope
                    }
                }
            }

            Text {
                anchors.right: parent.right
                anchors.rightMargin: s.px(18)
                anchors.verticalCenter: parent.verticalCenter
                text: recPane.text
                color: s.ink
                font.pixelSize: s.px(14)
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }

            Row {
                id: workRow
                anchors.centerIn: parent
                spacing: s.px(10)

                Shape {
                    id: spinner
                    readonly property real r: spinner.width / 2 - 1.5 * s.unit
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.px(16)
                    height: width
                    preferredRendererType: Shape.CurveRenderer
                    // Trilho apagado: o arco corre sobre um caminho.
                    ShapePath {
                        strokeColor: Qt.alpha(workPane.tint, s.dark ? 0.2 : 0.18)
                        strokeWidth: 2 * s.unit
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
                    // Claro: o tom pleno (já lê sobre o marfim); clarear o
                    // apagaria.
                    ShapePath {
                        strokeColor: s.dark ? Qt.lighter(workPane.tint, 1.15) : workPane.tint
                        strokeWidth: 2 * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: spinner.width / 2
                            centerY: spinner.width / 2
                            radiusX: spinner.r
                            radiusY: spinner.r
                            startAngle: s.arcAngle
                            sweepAngle: s.arcSweep
                        }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: workPane.text
                    color: s.ink
                    font.pixelSize: s.px(13)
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }

            onOnChanged: {
                if (on && s.live) {
                    doneIn.restart()
                } else if (on) {
                    draw = 1
                    badge.scale = 1
                }
            }
            // O selo pousa como todo selo da cápsula (pop), e o visto se
            // desenha em seguida.
            SequentialAnimation {
                id: doneIn
                ScriptAction { script: { donePane.draw = 0; badge.scale = 0.4 } }
                NumberAnimation {
                    target: badge; property: "scale"; to: 1; duration: Tokens.motion.pop
                    easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot
                }
                NumberAnimation { target: donePane; property: "draw"; to: 1; duration: Tokens.motion.rise; easing.type: Easing.OutCubic }
            }

            Row {
                id: doneRow
                anchors.centerIn: parent
                spacing: s.px(9)

                Shape {
                    id: badge
                    /// O desenho do visto foi feito num selo de 20: k leva
                    /// as coordenadas para o tamanho de agora.
                    readonly property real k: badge.width / 20
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.even(20)
                    height: width
                    preferredRendererType: Shape.CurveRenderer
                    // Escuro: o verde de sempre. Claro: o tom de "pronto" da
                    // janela (o verde claro some no marfim), num fundo leve.
                    ShapePath {
                        strokeColor: "transparent"
                        fillColor: s.dark ? Qt.alpha("#4cd07d", 0.22) : Qt.alpha(s.tone, 0.14)
                        PathRectangle { width: badge.width; height: badge.height; radius: badge.width / 2 }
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
                        strokeColor: s.dark ? "#5ee08f" : s.tone
                        strokeWidth: 2.2 * badge.k
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 5.8 * badge.k
                        startY: 10.4 * badge.k
                        PathLine { x: (5.8 + 3.2 * tick.k1) * badge.k; y: (10.4 + 3.2 * tick.k1) * badge.k }
                        PathLine { x: (9 + 5.6 * tick.k2) * badge.k; y: (13.6 - 6.2 * tick.k2) * badge.k }
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: donePane.text
                    color: s.ink
                    font.pixelSize: s.px(13)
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
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: Tokens.motion.rise; easing.type: Easing.OutCubic } }

            Row {
                id: alertRow
                anchors.centerIn: parent
                spacing: s.px(10)

                // O sinal é desenhado com formas, não com fonte: fica no
                // centro exato do selo e nítido em qualquer tamanho. Selo de
                // lado par e haste de 2 px: a haste cai inteira na grade.
                Item {
                    id: sign
                    anchors.verticalCenter: parent.verticalCenter
                    width: s.even(20)
                    height: width
                    // Escuro: o tom clareado sobre o preto. Claro: o tom
                    // pleno (4,4 a 4,6:1 sobre o selo no marfim).
                    readonly property color glyph: s.dark ? Qt.lighter(alertPane.tint, alertPane.isError ? 1.3 : 1.2)
                                                          : alertPane.tint
                    /// As medidas do sinal, em pixels inteiros, a partir do
                    /// desenho num selo de 20 ("!": haste 4,6–11,4 e ponto
                    /// 13,2; "i": ponto 4,4 e haste 8,6–15,4). Haste e ponto
                    /// nunca se encostam: o "i" não vira "l" no Pequeno.
                    readonly property real k: width / 20
                    readonly property int stroke: 2
                    readonly property int cx: (width - stroke) / 2
                    readonly property int bangTop: Math.round(4.6 * k)
                    readonly property int bangBottom: Math.round(11.4 * k)
                    readonly property int bangDot: Math.max(Math.round(13.2 * k), bangBottom + 1)
                    readonly property int iDot: Math.round(4.4 * k)
                    readonly property int iTop: Math.max(Math.round(8.6 * k), iDot + stroke + 1)
                    readonly property int iBottom: Math.round(15.4 * k)
                    Shape {
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillColor: Qt.alpha(alertPane.tint, s.dark ? 0.24 : 0.14)
                            PathRectangle { width: sign.width; height: sign.height; radius: sign.width / 2 }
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
                            PathRectangle {
                                x: sign.cx
                                y: alertPane.isError ? sign.bangTop : sign.iTop
                                width: sign.stroke
                                height: alertPane.isError ? sign.bangBottom - sign.bangTop : sign.iBottom - sign.iTop
                                radius: sign.stroke / 2
                            }
                            PathRectangle {
                                x: sign.cx
                                y: alertPane.isError ? sign.bangDot : sign.iDot
                                width: sign.stroke
                                height: sign.stroke
                                radius: sign.stroke / 2
                            }
                        }
                    }
                }
                Text {
                    id: alertText
                    anchors.verticalCenter: parent.verticalCenter
                    text: alertPane.text
                    color: alertPane.isError ? s.inkError : s.ink
                    font.pixelSize: s.px(13)
                    font.weight: Font.Medium
                    // Mensagem longa elide: a ilha para em 460 e o texto
                    // cabe no que sobra (margens e selo).
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, s.maxWidth - s.px(44) - sign.width - alertRow.spacing)
                }
            }
        }
    }
}
