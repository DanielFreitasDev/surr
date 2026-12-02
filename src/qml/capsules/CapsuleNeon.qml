import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Neon: um letreiro. Pílula preta com um tubo de neon no contorno, barras
 * espelhadas em volta da linha do meio (em cima a luz, embaixo o reflexo mais
 * fraco) e o texto num tom claro da cor, com brilho.
 *
 * O brilho não usa MultiEffect: é uma pilha de traços do mesmo contorno, do
 * mais largo e fraco ao mais fino e forte, com o núcleo quase branco tingido
 * da cor. Assim aparece igual no renderizador por software, e o traço mais
 * largo (30 px, metade para fora do tubo) se apaga 11 px além da pílula,
 * dentro da folga de 24 px. O brilho do texto são cópias dele, com alfa
 * baixo, deslocadas 1 px — nada de `layer`, que borraria no tamanho Grande.
 *
 * Ao aparecer, o letreiro "liga" (cintila e firma); trabalhando, um trecho
 * luminoso corre em volta do tubo; pronto, erro e aviso trocam a cor do tubo
 * com uma cintilação curta. O piscar é a identidade do estilo e fica fora da
 * tabela de movimento (CapsuleTokens.motion); o resto segue a tabela.
 *
 * Escura: o letreiro de sempre, com a sombra da placa em duas camadas
 * tingidas. Clara: "neon de dia". Luz difusa sobre o branco vira mancha, então
 * o tubo é um traço sólido de alto croma (a cor com saturação de neon, escura
 * só o bastante para ler sobre o corpo claro), com um fio claro dentro, o
 * vidro; o halo vira uma sombra colorida curta que cai para baixo (a luz vem
 * de cima). As barras espelhadas ficam, sólidas, com o reflexo mais leve, e o
 * texto é a cor aprofundada até 5:1. O piscar fica nos dois.
 *
 * Grade de pixels: medidas por px(); o tubo claro tem espessura inteira e o
 * eixo dele cai onde o traço cobre linhas inteiras; as barras têm largura
 * inteira, numa faixa de altura par, e ao vivo crescem contínuas (degraus de
 * pixel fariam a voz tremer).
 */
CapsuleStyle {
    id: s

    designWidth: 360
    designHeight: 58
    scalesItself: true

    // ---- Paleta -----------------------------------------------------------
    /// Neon é cor saturada e acesa: o azul de "transcrevendo" (#5a9fd4) e o
    /// âmbar do aviso são apagados demais para um tubo, e saem vivos daqui.
    /// Cor quase cinza (o "Branco" das amostras) fica como está: saturar
    /// inventaria um matiz que o usuário não escolheu.
    function neonize(col) {
        if (col.hslSaturation < 0.15) {
            return col
        }
        return Qt.hsla(col.hslHue, Math.max(col.hslSaturation, 0.9),
                       Math.min(0.62, Math.max(col.hslLightness, 0.55)), 1)
    }
    /// Neon de dia: a cor (que chega adaptada ao tema) com saturação de neon,
    /// e de novo adaptada, porque saturar em HSL muda a luminância. Quase
    /// cinza fica como está, pelo mesmo motivo do neonize; o corte é 0,2 e
    /// não 0,15 porque o "Branco" chega ao claro como o grafite #3d3a4f
    /// (saturação 0,155), que saturado viraria um anil que ninguém escolheu.
    function daylight(col) {
        if (col.hslSaturation < 0.2) {
            return Tokens.adapt(col, false)
        }
        return Tokens.adapt(Qt.hsla(col.hslHue, Math.max(col.hslSaturation, 0.9), col.hslLightness, 1), false)
    }
    readonly property bool byTone: s.working || s.success || s.error || s.notice
    readonly property color base: byTone ? s.tone : s.accent
    readonly property color c: s.dark ? neonize(base) : daylight(base)
    /// O miolo do tubo: quase branco aceso no escuro; no claro, o reflexo do
    /// vidro, a cor clareada.
    readonly property color cCore: Styles.mix(s.c, "#ffffff", s.dark ? 0.8 : 0.5)
    /// O texto: no escuro, a cor acesa quase branca; no neon de dia, a
    /// própria cor escurecida (OKLCH) até 5:1 sobre o corpo claro, para ler
    /// como cor e não como cinza.
    readonly property color cText: s.dark ? Styles.mix(s.c, "#ffffff", 0.62) : Tokens.legibleOn(s.c, Tokens.body(false), 5, false)

    // ---- Energia do tubo (a cintilação de letreiro) -----------------------
    /// 0 = tubo apagado (só o vidro), 1 = aceso. A cor troca de uma vez; a
    /// cintilação por cima esconde o salto, como num letreiro de verdade.
    property real power: 1
    // O piscar de letreiro: a identidade do estilo, fora da tabela de
    // movimento (CapsuleTokens.js, "Exceções").
    SequentialAnimation {
        id: ignite
        PropertyAction { target: s; property: "power"; value: 0.05 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 35 }
        NumberAnimation { target: s; property: "power"; to: 0.2; duration: 40 }
        NumberAnimation { target: s; property: "power"; to: 0.95; duration: 30 }
        PauseAnimation { duration: 30 }
        NumberAnimation { target: s; property: "power"; to: 0.4; duration: 45 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 60 }
    }
    SequentialAnimation {
        id: blink
        NumberAnimation { target: s; property: "power"; to: 0.3; duration: 35 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 40 }
        NumberAnimation { target: s; property: "power"; to: 0.55; duration: 45 }
        NumberAnimation { target: s; property: "power"; to: 1; duration: 55 }
    }
    onShownChanged: {
        if (s.shown && s.live) {
            ignite.restart()
        }
    }
    onPhaseChanged: {
        if ((s.success || s.error || s.notice) && s.live && !ignite.running) {
            blink.restart()
        }
    }
    onLiveChanged: {
        if (!s.live) {
            ignite.stop()
            blink.stop()
            s.power = 1
        }
    }

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: as barras não piscam entre sílabas.
    property real lv: 0
    /// Ângulo do arco do símbolo e posição do trecho que corre no tubo,
    /// integrados quadro a quadro (a velocidade muda com a fase).
    property real spin: 0
    property real run: 0
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.38 : 0.09
            s.lv += (target - s.lv) * k
            s.spin = (s.spin + frameTime * (s.working ? 420 : 260)) % 360
            if (s.working) {
                s.run = (s.run + frameTime * 440 * s.unit) % tube.perimeter
            }
        }
    }
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent
        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.96
        Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: Tokens.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Placa: preta no escuro, o corpo claro dos tokens no claro. Sombra
        // em duas camadas tingidas, como a Clássica: a ambiente vem de uma
        // placa igual por baixo (a de cima cobre o miolo); só com GPU. A
        // borda já vem misturada com o corpo (opaca): o ShadowedRectangle
        // pinta a borda sobre a sombra, e uma borda translúcida deixaria o
        // papel de parede claro vazar num anel.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: plate.color
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        Kirigami.ShadowedRectangle {
            id: plate
            anchors.fill: parent
            radius: height / 2
            color: s.dark ? Qt.rgba(0.02, 0.022, 0.03, 0.97) : Tokens.body(false)
            border.color: s.dark ? Qt.rgba(0.1, 0.105, 0.12, 0.97) : Tokens.edge(false)
            border.width: 1
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }

        // ---- O tubo -----------------------------------------------------------
        Item {
            id: tube
            /// A espessura do tubo claro (traço sólido), em pixels inteiros.
            readonly property int lineWidth: s.px(2.4)
            /// O eixo do traço: com espessura ímpar, no meio do pixel, para o
            /// traço cobrir linhas inteiras nas retas (nítido, não borrado).
            readonly property real inset: s.px(4) + (!s.dark && lineWidth % 2 ? 0.5 : 0)
            x: inset
            y: inset
            width: body.width - 2 * inset
            height: body.height - 2 * inset
            readonly property real r: height / 2
            readonly property real straight: width - 2 * r
            readonly property real perimeter: 2 * straight + 2 * Math.PI * r

            /// O ponto do contorno a `d` px do começo da reta de cima, no
            /// sentido horário (para o trecho que corre).
            function pointAt(d) {
                const p = ((d % perimeter) + perimeter) % perimeter
                const cy = r
                if (p < straight) {
                    return Qt.point(r + p, 0)
                }
                if (p < straight + Math.PI * r) {
                    const a = -Math.PI / 2 + (p - straight) / r
                    return Qt.point(r + straight + r * Math.cos(a), cy + r * Math.sin(a))
                }
                if (p < 2 * straight + Math.PI * r) {
                    return Qt.point(r + straight - (p - straight - Math.PI * r), height)
                }
                const a = Math.PI / 2 + (p - 2 * straight - Math.PI * r) / r
                return Qt.point(r + r * Math.cos(a), cy + r * Math.sin(a))
            }

            // O vidro do tubo, sempre visível: com a energia baixa (na
            // cintilação) o tubo parece apagado, não sumido.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: s.dark ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0.106, 0.086, 0.251, 0.12)
                    strokeWidth: s.dark ? 2.4 * s.unit : tube.lineWidth
                    fillColor: "transparent"
                    PathRectangle { width: tube.width; height: tube.height; radius: tube.r }
                }
            }

            // A luz: do traço mais largo e fraco ao núcleo. Os alfas foram
            // escolhidos para a soma cair suave (sem degrau visível) e
            // zerar na borda do traço mais largo. No claro, duas cópias da
            // cor, largas e fracas, deslocadas para baixo (a sombra colorida
            // que o tubo joga na placa), o traço sólido e o fio do vidro, que
            // fica na metade de cima do traço (é onde a luz de cima bate).
            Repeater {
                model: s.dark ? [
                    { w: 30, a: 0.035, core: false, dy: 0 },
                    { w: 21, a: 0.055, core: false, dy: 0 },
                    { w: 13, a: 0.1, core: false, dy: 0 },
                    { w: 7.5, a: 0.2, core: false, dy: 0 },
                    { w: 4, a: 0.5, core: false, dy: 0 },
                    { w: 2.4, a: 1, core: false, dy: 0 },
                    { w: 1.1, a: 1, core: true, dy: 0 }
                ] : [
                    { w: 7, a: 0.12, core: false, dy: 3 },
                    { w: 4, a: 0.26, core: false, dy: 1.5 },
                    { w: 0, a: 1, core: false, dy: 0 },
                    { w: 0.8, a: 0.85, core: true, dy: -0.4 }
                ]
                Shape {
                    id: glowLayer
                    required property var modelData
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    opacity: s.power
                    ShapePath {
                        strokeColor: Qt.alpha(glowLayer.modelData.core ? s.cCore : s.c, glowLayer.modelData.a)
                        // w 0: o traço sólido do claro, na espessura inteira.
                        strokeWidth: glowLayer.modelData.w > 0 ? glowLayer.modelData.w * s.unit : tube.lineWidth
                        fillColor: "transparent"
                        PathRectangle {
                            y: glowLayer.modelData.dy * s.unit
                            width: tube.width
                            height: tube.height
                            radius: tube.r
                        }
                    }
                }
            }

            // Trabalhando: um trecho luminoso corre em volta do tubo — a
            // cabeça quase branca e uma cauda que se apaga. Só a cabeça tem
            // o miolo branco; na cauda, pontos de 4 em 4 px só com a cor, ou
            // a cauda leria como contas enfileiradas.
            Repeater {
                model: 16
                Shape {
                    id: spark
                    required property int index
                    readonly property bool head: index === 0
                    // No claro, menores: a cabeça é um reflexo branco que
                    // corre no vidro, e a cauda engrossa o traço na cor.
                    readonly property real d: (s.dark ? (head ? 30 : 22 - index * 0.8) : (head ? 16 : 11 - index * 0.4)) * s.unit
                    readonly property point p: tube.pointAt(s.run - index * 4 * s.unit)
                    x: p.x - d / 2
                    y: p.y - d / 2
                    width: d
                    height: d
                    opacity: s.working ? s.power * (head ? 1 : 0.9 * Math.pow(1 - index / 16, 1.3)) : 0
                    Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade } }
                    visible: opacity > 0
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: spark.d / 2
                            centerY: spark.d / 2
                            focalX: centerX
                            focalY: centerY
                            centerRadius: spark.d / 2
                            GradientStop { position: 0; color: spark.head ? Qt.alpha("#ffffff", 0.95) : Qt.alpha(s.dark ? s.cCore : s.c, s.dark ? 0.5 : 0.7) }
                            GradientStop { position: s.dark ? 0.14 : 0.3; color: spark.head ? Qt.alpha(s.dark ? s.cCore : "#ffffff", 0.85) : Qt.alpha(s.c, s.dark ? 0.45 : 0.5) }
                            GradientStop { position: s.dark ? 0.38 : 0.55; color: Qt.alpha(s.c, s.dark ? 0.35 : 0.3) }
                            GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                        }
                        PathRectangle { width: spark.d; height: spark.d; radius: spark.d / 2 }
                    }
                }
            }
        }

        // ---- Símbolo à esquerda ------------------------------------------------
        // No centro do semicírculo esquerdo do tubo.
        Item {
            id: sign
            x: Math.round(tube.x + tube.r - width / 2)
            y: Math.round((body.height - height) / 2)
            width: s.px(24)
            height: width
            /// Os símbolos são desenhados na grade de 24 e escalados.
            readonly property real k: width / 24
            function pt(x, y) {
                return Qt.point(x * k, y * k)
            }

            // Gravando: um ponto aceso que pulsa com a voz. No claro, um ponto
            // sólido (o miolo claro sumiria no branco) com a sombra colorida
            // curta logo abaixo, como o tubo.
            Shape {
                id: dotShadow
                readonly property real d: 16 * s.unit
                anchors.centerIn: parent
                anchors.verticalCenterOffset: 2 * s.unit
                width: d
                height: d
                visible: s.recording && !s.dark
                opacity: s.power
                scale: 0.75 + 0.4 * s.shownLevel
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: dotShadow.d / 2
                        centerY: dotShadow.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: dotShadow.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.c, 0.32) }
                        GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                    }
                    PathRectangle { width: dotShadow.d; height: dotShadow.d; radius: dotShadow.d / 2 }
                }
            }
            Shape {
                id: dot
                readonly property real d: (s.dark ? 30 : 13) * s.unit
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.recording
                opacity: s.power
                scale: 0.75 + 0.4 * s.shownLevel
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: dot.d / 2
                        centerY: dot.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: dot.d / 2
                        GradientStop { position: 0; color: s.dark ? s.cCore : s.c }
                        GradientStop { position: s.dark ? 0.17 : 0.85; color: s.dark ? s.cCore : s.c }
                        GradientStop { position: s.dark ? 0.24 : 0.95; color: Qt.alpha(s.c, s.dark ? 0.85 : 0.4) }
                        GradientStop { position: s.dark ? 0.45 : 0.97; color: Qt.alpha(s.c, s.dark ? 0.2 : 0.2) }
                        GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                    }
                    PathRectangle { width: dot.d; height: dot.d; radius: dot.d / 2 }
                }
            }

            // Arco (preparando, trabalhando) e os símbolos do desfecho,
            // desenhados como tubo também: traço largo fraco, traço da cor e
            // núcleo claro. No claro, como o tubo de dia: sombra colorida
            // curta embaixo e o traço sólido.
            Repeater {
                model: s.dark ? [
                    { w: 8, a: 0.16, core: false, dy: 0 },
                    { w: 4.5, a: 0.38, core: false, dy: 0 },
                    { w: 2.2, a: 1, core: false, dy: 0 },
                    { w: 0.9, a: 1, core: true, dy: 0 }
                ] : [
                    { w: 4, a: 0.2, core: false, dy: 1.5 },
                    { w: 2.2, a: 1, core: false, dy: 0 }
                ]
                Shape {
                    id: glyph
                    required property var modelData
                    width: sign.width
                    height: sign.height
                    y: modelData.dy * s.unit
                    preferredRendererType: Shape.CurveRenderer
                    opacity: s.power
                    readonly property color ink: Qt.alpha(modelData.core ? s.cCore : s.c, modelData.a)
                    readonly property bool arc: s.preparing || s.working

                    ShapePath {
                        strokeColor: glyph.arc ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: 12 * sign.k
                            centerY: 12 * sign.k
                            radiusX: 9 * sign.k
                            radiusY: 9 * sign.k
                            startAngle: s.live ? s.spin : 30
                            sweepAngle: 250
                        }
                    }
                    ShapePath {
                        strokeColor: s.success ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        PathPolyline { path: [sign.pt(5.5, 12.5), sign.pt(10, 17), sign.pt(18.5, 7.5)] }
                    }
                    ShapePath {
                        strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: s.notice ? [sign.pt(12, 10.5), sign.pt(12, 18.5)] : [sign.pt(12, 5), sign.pt(12, 14)] }
                    }
                    ShapePath {
                        strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                        strokeWidth: (glyph.modelData.w + 0.8) * s.unit
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: s.notice ? [sign.pt(12, 5.6), sign.pt(12, 5.7)] : [sign.pt(12, 18.6), sign.pt(12, 18.7)] }
                    }
                }
            }
        }

        // ---- Barras espelhadas ---------------------------------------------
        // Em cima da linha do meio, a luz; embaixo, o reflexo dela, mais
        // fraco — como neon sobre um balcão escuro. Cada barra é um traço
        // largo translúcido (o brilho) com um núcleo claro. No claro, o
        // brilho some (sobre o branco seria mancha): a barra é a cor sólida
        // e o reflexo, a cor a 32 %.
        //
        // Na grade: a faixa tem altura par e o fio do meio ocupa a linha de
        // pixels `mid`, com 1 px de folga até a barra de cima e a de baixo.
        Item {
            id: bars
            readonly property int count: 28
            readonly property int slot: s.px(7)
            readonly property int barWidth: s.px(3)
            readonly property int gap: s.px(1)
            readonly property int mid: height / 2
            x: s.px(54)
            y: Math.round((body.height - height) / 2)
            width: count * slot - (slot - barWidth)
            height: s.even(48)
            opacity: s.recording ? s.power : 0
            Behavior on opacity { NumberAnimation { duration: Tokens.motion.fade } }
            visible: opacity > 0

            // A linha do meio: um fio de luz de 1 px que se apaga nas pontas.
            Rectangle {
                x: -s.px(6)
                width: bars.width + s.px(12)
                height: 1
                y: bars.mid
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.c, s.dark ? 0.4 : 0.45) }
                    GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                }
            }

            Repeater {
                model: bars.count
                Item {
                    id: bar
                    required property int index
                    readonly property real u: index / (bars.count - 1)
                    /// Mais alta no meio, como uma voz; as pontas não zeram, ou
                    /// as barras curtas leriam como uma fileira de pontos.
                    readonly property real envelope: 0.3 + 0.7 * Math.pow(Math.sin(Math.PI * (0.06 + 0.88 * u)), 1.3)
                    // Ondas largas (vizinhas parecidas) e uma fina, para
                    // textura: lê como voz, não como ruído.
                    readonly property real speech: {
                        const tt = s.shownTime
                        return 0.55 + 0.26 * Math.sin(tt * 6.4 - index * 0.38)
                                + 0.15 * Math.sin(tt * 2.9 + index * 0.23)
                                + 0.06 * Math.sin(tt * 11.7 - index * 0.71)
                    }
                    /// Meia altura (para cada lado da linha do meio), na escala 1.
                    readonly property real exact: 2 + s.shownLevel * 17 * envelope * speech
                    /// Ao vivo, contínua (a voz corre a cada quadro); parada,
                    /// em pixels inteiros.
                    readonly property real half: s.live && s.recording ? exact * s.unit : s.px(exact)
                    readonly property real mirror: s.live && s.recording ? 0.8 * exact * s.unit : s.px(0.8 * exact)
                    x: index * bars.slot
                    width: bars.barWidth
                    height: bars.height

                    // Luz (em cima).
                    Rectangle {
                        visible: s.dark
                        x: -s.px(2)
                        y: lightCore.y - s.px(2)
                        width: bar.width + s.px(4)
                        height: bar.half + s.px(4)
                        radius: width / 2
                        color: Qt.alpha(s.c, 0.3)
                    }
                    Rectangle {
                        id: lightCore
                        y: bars.mid - bars.gap - bar.half
                        width: bar.width
                        height: bar.half
                        radius: width / 2
                        color: s.dark ? s.cCore : s.c
                    }
                    // Reflexo (embaixo): a mesma barra, mais fraca e mais curta.
                    Rectangle {
                        visible: s.dark
                        x: -s.px(2)
                        y: mirrorCore.y - s.px(2)
                        width: bar.width + s.px(4)
                        height: bar.mirror + s.px(4)
                        radius: width / 2
                        color: Qt.alpha(s.c, 0.14)
                    }
                    Rectangle {
                        id: mirrorCore
                        y: bars.mid + 1 + bars.gap
                        width: bar.width
                        height: bar.mirror
                        radius: width / 2
                        color: Qt.alpha(s.c, s.dark ? 0.6 : 0.32)
                    }
                }
            }
        }

        // ---- Texto ----------------------------------------------------------
        // Brilho do texto: cópias com alfa baixo, deslocadas 1 px em volta
        // (e 1,5 px nas diagonais, mais fracas). Texto de verdade, nítido em
        // qualquer tamanho; a cópia some junto com a energia do tubo. No
        // claro, uma cópia só, da cor, 1 px abaixo: a sombra colorida curta
        // do tubo, agora no texto.
        Item {
            id: caption
            x: s.recording ? bars.x + bars.width + s.px(16) : bars.x
            Behavior on x { NumberAnimation { duration: Tokens.motion.morph; easing.type: Easing.OutCubic } }
            width: body.width - x - s.px(30)
            height: body.height
            /// O topo do texto, arredondado: meio pixel borraria as letras.
            readonly property int textY: Math.round((height - mainText.height) / 2)

            Repeater {
                model: s.dark ? [
                    { dx: -1, dy: 0, a: 0.3 }, { dx: 1, dy: 0, a: 0.3 },
                    { dx: 0, dy: -1, a: 0.3 }, { dx: 0, dy: 1, a: 0.3 },
                    { dx: -1.5, dy: -1.5, a: 0.12 }, { dx: 1.5, dy: -1.5, a: 0.12 },
                    { dx: -1.5, dy: 1.5, a: 0.12 }, { dx: 1.5, dy: 1.5, a: 0.12 }
                ] : [
                    { dx: 0, dy: 1, a: 0.22 }
                ]
                Text {
                    required property var modelData
                    x: modelData.dx * s.unit
                    y: caption.textY + modelData.dy * s.unit
                    width: caption.width
                    text: s.label
                    color: Qt.alpha(s.c, modelData.a * s.power)
                    font: mainText.font
                    elide: Text.ElideRight
                }
            }
            Text {
                id: mainText
                y: caption.textY
                width: caption.width
                text: s.label
                color: s.cText
                opacity: 0.4 + 0.6 * s.power
                font.pixelSize: s.px(14)
                font.weight: Font.DemiBold
                font.letterSpacing: 0.4 * s.unit
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
