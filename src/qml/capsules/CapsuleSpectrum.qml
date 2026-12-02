import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * Espectro: um analisador de espectro largo, como o de um equalizador de
 * estúdio. Pílula quase preta, 56 barras finas espelhadas em volta da linha
 * do meio (a metade de baixo é um reflexo, mais apagado) e as cores
 * percorrendo um arco-íris que nasce da cor da cápsula e gira o matiz por
 * 0,7 de volta. Em cima de cada barra, um "pico" que segura um instante e cai
 * com gravidade, como nos analisadores de verdade.
 *
 * Só existe um número de nível (o microfone não manda bandas): o "espectro"
 * é sintetizado. Cada barra tem um ruído suave próprio (somas de senos com
 * frequências diferentes por barra), uma inclinação espectral de voz (graves
 * e o primeiro formante mais altos, agudos caindo) e tudo vezes o nível
 * suavizado. Lê como voz, não como barulho aleatório.
 *
 * Fases: preparando, as barras ondulam rente à linha; trabalhando, barras
 * baixas na cor do estado e um brilho que varre de um lado a outro;
 * pronto, erro e aviso, as barras se recolhem numa linha fina na cor do
 * estado e o texto aparece com o selo do estado.
 *
 * Escura: a pílula quase preta de sempre, onde o arco-íris brilha. Clara:
 * pílula branca opaca, e cada matiz do arco-íris passa pela regra da
 * cápsula clara (CapsuleTokens.adapt: mesmo matiz, luminosidade até 3,2:1
 * sobre o branco); sem isso o amarelo e o verde sumiriam no branco. O
 * reflexo continua mais leve que as barras, o pico vira uma tampa mais
 * escura (no claro, luz é tinta) e as luzes de fundo viram um tingido leve.
 *
 * Grade de pixels: toda medida passa por px(); as barras têm largura inteira,
 * x inteiro e, paradas (miniatura), altura e posição inteiras, com a linha do
 * horizonte numa fileira de pixel. Ao vivo as alturas são contínuas: mudam a
 * cada quadro, e degraus de pixel fariam o espectro tremer.
 *
 * Tudo é Rectangle sem gradiente e forma (QtQuick.Shapes): o renderizador por
 * software desenha igual, sem MultiEffect. Um FrameAnimation só recalcula as
 * alturas e os picos.
 */
CapsuleStyle {
    id: s

    designWidth: 480
    designHeight: 60

    readonly property int count: 56

    // ---- Paleta -----------------------------------------------------------
    // Com a cor "Branco" o matiz vem -1 (cor sem matiz): o arco-íris nasce
    // do vermelho e a saturação mínima garante que ele exista.
    readonly property real hue: s.accent.hslHue < 0 ? 0 : s.accent.hslHue
    readonly property real sat: Math.max(0.85, s.accent.hslSaturation)
    readonly property real lum: Math.max(0.6, Math.min(0.68, s.accent.hslLightness))
    function rainbow(u) {
        return Qt.hsla((s.hue + 0.7 * u) % 1, s.sat, s.lum, 1)
    }
    /// O arco-íris das 56 barras, já no tema: no escuro, o de hoje; no
    /// claro, cada matiz escurecido até ler sobre o corpo. Calculado uma vez
    /// por cor e tema (o adapt é um laço em OKLCH: por barra e por quadro
    /// seria caro à toa).
    readonly property var palette: {
        const out = []
        for (let i = 0; i < s.count; ++i) {
            const c = s.rainbow(i / (s.count - 1))
            out.push(s.dark ? c : Qt.color(Tokens.adapt(c, false)))
        }
        return out
    }
    /// A cor do arco-íris na posição u (0 a 1) da faixa.
    function hueAt(u) {
        return s.palette[Math.round(Math.max(0, Math.min(1, u)) * (s.count - 1))]
    }
    /// O brilho que varre: luz no escuro; no claro, um tom mais vivo do
    /// estado que ainda lê sobre o branco.
    readonly property color sweepColor: s.dark ? Qt.lighter(s.tone, 1.7) : Qt.color(Tokens.adapt(Qt.lighter(s.tone, 1.45), false))
    /// A marca do selo: escura sobre os tons claros do tema escuro (e sobre
    /// o âmbar do aviso no claro), branca sobre os tons profundos do claro
    /// (Tokens.onTone).
    readonly property color markInk: Tokens.onTone(s.dark, s.tone)
    /// Medida que se mexe a cada quadro ao vivo; parada, na grade.
    function snap(v) {
        return s.live ? v : Math.round(v)
    }
    function blend(a, b, k) {
        return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1)
    }
    /// 0 = arco-íris, 1 = a cor do estado.
    property real toneMix: s.listening ? 0 : 1
    Behavior on toneMix { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    readonly property bool settled: s.success || s.error || s.notice
    /// Pronto, erro e aviso: as barras assentam na linha.
    property real calm: s.settled ? 1 : 0
    Behavior on calm { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    /// O brilho que varre, aceso só enquanto trabalha.
    property real sweepOn: s.working ? 1 : 0
    Behavior on sweepOn { NumberAnimation { duration: s.motion.morph } }

    function barColor(u) {
        const base = s.blend(s.hueAt(u), s.tone, s.toneMix * 0.88)
        if (s.sweepOn <= 0.001) {
            return base
        }
        const d = (u - s.shownSweep) / 0.09
        return s.blend(base, s.sweepColor, 0.75 * s.sweepOn * Math.exp(-d * d))
    }

    // ---- Espectro sintetizado ---------------------------------------------
    property real t: 0
    /// Nível suavizado: sobe rápido, desce devagar.
    property real lv: 0
    /// Posição do brilho que varre (0 a 1), ida e volta.
    property real sweep: 0.5
    property var bands: []
    property var peaks: []
    property var fall: []
    property var hold: []

    /// A altura-alvo (0 a 1) da barra i, no instante `time`, com o nível `level`.
    function target(i, time, level) {
        const u = i / (s.count - 1)
        // Ruído suave: três senos por barra, com frequências que mudam de uma
        // barra para outra (vizinhas parecidas, distantes independentes).
        const n = 0.52
                + 0.22 * Math.sin(time * 5.1 + i * 0.57)
                + 0.15 * Math.sin(time * (7.3 + (i % 5) * 0.9) - i * 1.13 + 1.7)
                + 0.11 * Math.sin(time * 12.9 + i * i * 0.071)
        if (s.recording) {
            // Inclinação de voz: graves e o primeiro formante (~1/5 da faixa)
            // mais altos, agudos caindo; as duas primeiras barras um pouco
            // abaixo, como o corte de graves de um microfone.
            // A potência 0,8 comprime: com a inclinação pura (medido no
            // quadro parado) os agudos ficavam em 2 a 3 px e o espectro
            // parecia morto da metade para a direita.
            const f = (u - 0.18) / 0.22
            const tilt = (0.6 + 0.4 * Math.exp(-f * f)) * (1 - 0.32 * u) * (0.7 + 0.3 * Math.min(1, u / 0.05))
            return Math.max(0.03, Math.min(1, Math.pow(level * 1.5 * tilt * n, 0.8)))
        }
        if (s.preparing) {
            return 0.05 + 0.035 * (0.5 + 0.5 * Math.sin(time * 2.4 - i * 0.28))
        }
        if (s.working) {
            const d = (u - (s.live ? s.sweep : 0.35)) / 0.1
            return 0.07 + 0.05 * n + 0.22 * Math.exp(-d * d)
        }
        return 0
    }

    FrameAnimation {
        running: s.animating
        onTriggered: {
            const dt = Math.min(frameTime, 0.05)
            s.t += dt
            const goal = s.recording ? s.level : 0
            s.lv += (goal - s.lv) * (goal > s.lv ? 0.4 : 0.08)
            s.sweep = 0.5 - 0.5 * Math.cos(s.t * 2.1)
            const b = s.bands.length === s.count ? s.bands.slice() : new Array(s.count).fill(0)
            const p = s.peaks.length === s.count ? s.peaks.slice() : new Array(s.count).fill(0)
            const v = s.fall.length === s.count ? s.fall.slice() : new Array(s.count).fill(0)
            const h = s.hold.length === s.count ? s.hold.slice() : new Array(s.count).fill(0)
            for (let i = 0; i < s.count; ++i) {
                const want = s.target(i, s.t, s.lv)
                b[i] += (want - b[i]) * (want > b[i] ? 0.55 : 0.2)
                // Pico: segura 0,3 s e cai acelerando, como um de verdade.
                if (b[i] >= p[i]) {
                    p[i] = b[i]
                    v[i] = 0
                    h[i] = 0.3
                } else if (h[i] > 0) {
                    h[i] -= dt
                } else {
                    v[i] += 2.4 * dt
                    p[i] = Math.max(b[i], p[i] - v[i] * dt)
                }
            }
            s.bands = b
            s.peaks = p
            s.fall = v
            s.hold = h
        }
    }

    // Parada (miniatura da galeria): um instante fixo e vivo do espectro, com
    // os picos em alturas variadas acima das barras (pseudoaleatório fixo).
    // Ao vivo não se calcula nada aqui: a ligação dependeria do relógio e
    // refaria as 56 barras a cada quadro à toa.
    readonly property var stillBands: {
        const out = []
        if (s.live) {
            return out
        }
        for (let i = 0; i < s.count; ++i) {
            out.push(s.target(i, 1.7, s.level))
        }
        return out
    }
    readonly property var stillPeaks: {
        const out = []
        if (s.live) {
            return out
        }
        for (let i = 0; i < s.count; ++i) {
            const r = Math.abs(Math.sin(i * 12.9898) * 43758.5453) % 1
            out.push(s.recording ? Math.min(1, s.stillBands[i] + 0.04 + 0.16 * r) : s.stillBands[i])
        }
        return out
    }
    readonly property var shownBands: s.live && s.bands.length === s.count ? s.bands : s.stillBands
    readonly property var shownPeaks: s.live && s.peaks.length === s.count ? s.peaks : s.stillPeaks
    readonly property real shownLevel: s.live ? s.lv : (s.recording ? s.level : 0)
    readonly property real shownSweep: s.live ? s.sweep : 0.35

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.92
        transform: Translate {
            id: shake
            y: s.shown ? 0 : 6 * s.unit
            Behavior on y { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        Behavior on scale {
            NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
        }

        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -5 * s.unit; duration: 55 }
            NumberAnimation { target: shake; property: "x"; to: 4 * s.unit; duration: 70 }
            NumberAnimation { target: shake; property: "x"; to: -2 * s.unit; duration: 70 }
            NumberAnimation { target: shake; property: "x"; to: 0; duration: 80 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Halo na cor da cápsula (ou do estado). O gradiente zera no círculo
        // de um quadrado, achatado depois na elipse: num retângulo achatado
        // ele acabaria antes de zerar e a borda apareceria reta. Passa 16 px
        // em cima e embaixo, dentro da folga de 24 px da janela. No claro,
        // mais leve: luz sobre o branco vira mancha.
        Shape {
            id: halo
            readonly property real d: s.px(200)
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.25 + 0.55 * s.shownLevel + 0.3 * s.calm + 0.2 * s.sweepOn
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: halo.d / 2
                    centerY: halo.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: halo.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.blend(s.hueAt(0.35), s.tone, s.toneMix), s.dark ? 0.34 : 0.2) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.blend(s.hueAt(0.35), s.tone, s.toneMix), s.dark ? 0.12 : 0.06) }
                    GradientStop { position: 1; color: Qt.alpha(s.blend(s.hueAt(0.35), s.tone, s.toneMix), 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                xScale: (body.width + s.px(50)) / halo.d
                yScale: (body.height + s.px(32)) / halo.d
            }
        }

        // Sombra em duas camadas, uma luz só, de cima, como a da Clássica e
        // a da Ilha: a ambiente (larga e leve) e a de contato (curta e
        // firme), com os valores e a cor de CapsuleTokens. Corpo
        // transparente: a pílula deixa passar um pouco do que está atrás, e
        // um corpo opaco por baixo trocaria esse fundo pela cor dele. Antes,
        // uma faixa com gradiente só vertical e lados retos, que se lia como
        // uma laje sob a pílula (revisão "olho fresco" da 0.6). Só existe com
        // GPU; no software, a borda separa a cápsula do papel de parede.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
        }

        // Pílula quase preta no escuro: o arco-íris precisa de fundo escuro
        // para brilhar. No claro, opaca, do branco em cima ao corpo claro dos
        // tokens embaixo: cada matiz é adaptado para 3,2:1 sobre esse corpo, e
        // com 0,97 de opacidade e o fundo em #f4f3fc o acento caía a 2,85:1
        // sobre papel de parede escuro (medido com tools/design/medir.py).
        Shape {
            id: pill
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: pill.height
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(0.075, 0.075, 0.1, 0.95) : "#ffffff" }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(0.03, 0.03, 0.045, 0.96) : Tokens.body(false) }
                }
                PathRectangle { width: pill.width; height: pill.height; radius: pill.height / 2 }
            }
        }

        // Luz de fundo das barras: três manchas nas cores do trecho do
        // arco-íris embaixo delas, mais fortes com a voz. Cada uma cabe na
        // altura útil da pílula (elipse que zera no próprio contorno). No
        // claro, um tingido leve: quem dá a cor são as barras.
        Repeater {
            model: 3
            Shape {
                id: backlight
                required property int index
                readonly property real d: s.px(100)
                readonly property real u: 0.17 + 0.33 * index
                x: field.x + field.width * u - d / 2
                y: body.height / 2 - d / 2
                width: d
                height: d
                preferredRendererType: Shape.CurveRenderer
                opacity: (0.15 + 0.6 * s.shownLevel) * (1 - s.toneMix)
                visible: opacity > 0.01
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: backlight.d / 2
                        centerY: backlight.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: backlight.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.hueAt(backlight.u), s.dark ? 0.3 : 0.12) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.hueAt(backlight.u), s.dark ? 0.1 : 0.04) }
                        GradientStop { position: 1; color: Qt.alpha(s.hueAt(backlight.u), 0) }
                    }
                    PathRectangle { width: backlight.d; height: backlight.d }
                }
                transform: Scale {
                    origin.x: backlight.d / 2
                    origin.y: backlight.d / 2
                    xScale: field.width * 0.42 / backlight.d
                    yScale: (body.height - s.px(12)) / backlight.d
                }
            }
        }

        // O brilho que varre enquanto trabalha (acompanha a corcova das barras).
        Shape {
            id: sweeper
            readonly property real d: s.px(100)
            x: field.x + field.width * s.shownSweep - d / 2
            y: body.height / 2 - d / 2
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: s.sweepOn
            visible: opacity > 0.01
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: sweeper.d / 2
                    centerY: sweeper.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: sweeper.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.tone, s.dark ? 0.45 : 0.2) }
                    GradientStop { position: 0.45; color: Qt.alpha(s.tone, s.dark ? 0.15 : 0.07) }
                    GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                }
                PathRectangle { width: sweeper.d; height: sweeper.d }
            }
            transform: Scale {
                origin.x: sweeper.d / 2
                origin.y: sweeper.d / 2
                xScale: s.px(120) / sweeper.d
                yScale: (body.height - s.px(14)) / sweeper.d
            }
        }

        // Fio de borda: na gravação, o próprio arco-íris passando embaixo; fora
        // dela, a cor do estado. Anel de 1 px físico pela regra par-ímpar. No
        // claro, mais opaco: é o que separa a pílula de um papel de parede
        // branco quando não há sombra.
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
                    x2: rim.width
                    y2: 0
                    GradientStop { position: 0.1; color: Qt.alpha(s.blend(s.hueAt(0), s.tone, s.toneMix), s.dark ? 0.32 : 0.42) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.blend(s.hueAt(0.45), s.tone, s.toneMix), s.dark ? 0.32 : 0.42) }
                    GradientStop { position: 0.9; color: Qt.alpha(s.blend(s.hueAt(0.9), s.tone, s.toneMix), s.dark ? 0.32 : 0.42) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }
        // Reflexo de cima: o vidro pega luz. A forma é a pílula inteira (1 px
        // para dentro) e quem para na metade é o gradiente: o retângulo de
        // meia altura de antes tinha o raio do canto limitado à metade do
        // lado menor (o PathRectangle limita) e vazava para fora da curva da
        // pílula, numa cunha clara nas pontas de cima.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height * 0.5
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.08 : 0.6) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
            }
        }

        // ---- As barras ----------------------------------------------------
        // A largura é o que o texto deixa: com mensagem longa, o espectro
        // (já recolhido na linha) encolhe e o texto ganha o espaço.
        Item {
            id: field
            x: s.px(26)
            y: s.px(6)
            height: body.height - s.px(12)
            width: body.width - x - s.px(14) - info.width - s.px(22)
            Behavior on width { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }

            readonly property real mid: height / 2
            /// O horizonte: a fileira de pixel inteira entre a barra e o
            /// reflexo (antes, meio pixel de cada lado de um meio fracionário,
            /// que deixava a base de toda barra borrada).
            readonly property int horizon: Math.round(mid - 0.5)
            /// Meia altura máxima da barra de cima (o reflexo é mais curto).
            readonly property real reach: mid - s.px(4)
            readonly property real slot: width / s.count
            /// Largura inteira: 3 px na escala 1 quando cabe (42% da vaga),
            /// nunca menos de 1.
            readonly property int barWidth: Math.max(1, Math.min(s.px(3), Math.round(slot * 0.42)))

            Repeater {
                model: s.count
                Item {
                    id: bar
                    required property int index
                    readonly property real u: index / (s.count - 1)
                    readonly property color hueColor: s.barColor(u)
                    readonly property real level: s.shownBands[index] || 0
                    readonly property real peak: s.shownPeaks[index] || 0
                    readonly property real px: s.snap(Math.max(1, level * field.reach))
                    readonly property real peakTop: s.snap(Math.max(bar.px, bar.peak * field.reach))

                    // Pixel inteiro: no renderizador por software, barra de 3 px
                    // em posição fracionária sai ora com 3, ora com 4 px.
                    x: Math.round(index * field.slot + (field.slot - width) / 2)
                    width: field.barWidth
                    height: field.height
                    opacity: 1 - s.calm
                    visible: opacity > 0.01

                    // De cima: a barra, assentada no horizonte (a fileira de
                    // folga entre ela e o reflexo marca a linha).
                    Rectangle {
                        width: parent.width
                        radius: width / 2
                        y: field.horizon - bar.px
                        height: bar.px
                        color: bar.hueColor
                    }
                    // De baixo: o reflexo, mais curto e mais leve que a barra
                    // (no claro ainda mais: a cor translúcida sobre o branco
                    // já clareia).
                    Rectangle {
                        width: parent.width
                        radius: width / 2
                        y: field.horizon + 1
                        height: s.snap(Math.max(1, bar.px * 0.8))
                        color: bar.hueColor
                        opacity: s.dark ? 0.38 : 0.32
                    }
                    // Picos: só na gravação, onde contam a história da voz.
                    // Escuro: luz (a cor clareada). Claro: uma tampa mais
                    // escura, que lê sobre o branco.
                    Rectangle {
                        width: parent.width
                        height: s.px(2)
                        radius: height / 2
                        y: field.horizon - bar.peakTop - s.snap(3.5 * s.unit)
                        color: s.dark ? Qt.lighter(bar.hueColor, 1.35) : Qt.darker(bar.hueColor, 1.2)
                        opacity: s.recording && bar.peak > 0.06 ? 0.95 : 0
                        Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                    }
                    Rectangle {
                        width: parent.width
                        height: s.snap(1.5 * s.unit)
                        radius: height / 2
                        y: field.horizon + 1 + s.snap(bar.peakTop * 0.8 + 2.5 * s.unit)
                        color: bar.hueColor
                        opacity: s.recording && bar.peak > 0.06 ? (s.dark ? 0.32 : 0.28) : 0
                        Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                    }
                }
            }

            // A linha em que as barras assentam: fina, na cor do estado, que
            // some nas pontas; e uma bainha de luz em volta dela.
            Shape {
                id: sheath
                readonly property real d: s.px(60)
                x: parent.width / 2 - d / 2
                y: field.mid - d / 2
                width: d
                height: d
                visible: s.calm > 0.01
                opacity: s.calm
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sheath.d / 2
                        centerY: sheath.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: sheath.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.tone, s.dark ? 0.5 : 0.24) }
                        GradientStop { position: 0.4; color: Qt.alpha(s.tone, s.dark ? 0.18 : 0.08) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: sheath.d; height: sheath.d }
                }
                transform: Scale {
                    origin.x: sheath.d / 2
                    origin.y: sheath.d / 2
                    xScale: field.width / sheath.d
                    yScale: s.px(14) / sheath.d
                }
            }
            Shape {
                id: line
                width: parent.width
                height: s.px(2)
                // Na grade, colada ao horizonte das barras.
                y: Math.round(field.mid - height / 2)
                visible: s.calm > 0.01
                opacity: s.calm
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: line.width
                        y2: 0
                        GradientStop { position: 0; color: Qt.alpha(s.tone, 0) }
                        // Escuro: luz que clareia no meio. Claro: a própria cor,
                        // cheia no meio (clarear sobre o branco a apagaria).
                        GradientStop { position: 0.25; color: Qt.alpha(s.dark ? Qt.lighter(s.tone, 1.2) : s.tone, 0.8) }
                        GradientStop { position: 0.5; color: s.dark ? Qt.lighter(s.tone, 1.45) : s.tone }
                        GradientStop { position: 0.75; color: Qt.alpha(s.dark ? Qt.lighter(s.tone, 1.2) : s.tone, 0.8) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: line.width; height: line.height; radius: line.height / 2 }
                }
            }
        }

        // ---- O texto, na ponta direita ----------------------------------------
        Row {
            id: info
            anchors.right: parent.right
            anchors.rightMargin: s.px(22)
            // Na grade: centrar pela âncora daria meio pixel com corpo de
            // altura ímpar (Pequena: 51 px).
            y: Math.round((body.height - height) / 2)
            spacing: s.px(8)
            /// O que sobra para o texto depois de um mínimo para o espectro.
            readonly property real room: body.width - field.x - s.px(14) - s.px(22) - s.px(s.settled ? 60 : 140) - (glyph.visible ? glyph.width + spacing : 0)

            // Selo do estado: forma, não Rectangle (o renderizador por software
            // faria o círculo pequeno octogonal).
            Item {
                id: glyph
                anchors.verticalCenter: parent.verticalCenter
                width: s.px(18)
                height: width
                visible: s.settled
                scale: s.settled ? 1 : 0.4
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        // A luz de cima à esquerda: no claro mais curta, para
                        // a marca branca continuar lendo.
                        fillGradient: RadialGradient {
                            centerX: glyph.width / 3
                            centerY: glyph.width * 5 / 18
                            focalX: centerX
                            focalY: centerY
                            centerRadius: glyph.width * 5 / 6
                            GradientStop { position: 0; color: Qt.lighter(s.tone, s.dark ? 1.4 : 1.2) }
                            GradientStop { position: 1; color: s.tone }
                        }
                        PathRectangle { width: glyph.width; height: glyph.height; radius: glyph.width / 2 }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -0.5 * s.unit
                    text: s.success ? "✓" : (s.error ? "!" : "i")
                    color: s.markInk
                    font.pixelSize: s.px(11)
                    font.bold: true
                }
            }

            Text {
                id: caption
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(implicitWidth, info.room))
                text: s.label
                // O tempo é discreto (pequeno, levemente apagado): quem fala é
                // o espectro. Mensagem tem tamanho de leitura.
                color: s.error ? Tokens.inkError(s.dark) : (s.recording ? Tokens.inkSoft(s.dark) : Tokens.ink(s.dark))
                font.pixelSize: s.px(s.recording ? 12 : 13)
                font.weight: Font.DemiBold
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
