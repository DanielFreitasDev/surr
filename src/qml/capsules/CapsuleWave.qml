import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * Onda: ondas que respiram com a sua voz, no espírito dos assistentes de voz
 * de hoje. Quatro ondas translúcidas se sobrepõem numa pílula, cada uma com
 * frequência, fase e velocidade próprias, em cores nascidas da cor da cápsula
 * (ela, uma variação dela e as duas vizinhas no círculo de cores). Elas se
 * encontram nas pontas e crescem no meio, onde a voz está.
 *
 * Cada onda é uma corrente de "lentes": a curva de cima vai, o espelho dela
 * volta, e o polígono fecha nos cruzamentos com a linha do meio. Com fases
 * diferentes, as lentes de uma onda caem entre as das outras, e o conjunto
 * parece um fio de luz que vibra.
 *
 * Fases: preparando, as ondas quase paradas, respirando; gravando, a
 * amplitude segue o nível suavizado (sobe rápido, desce devagar); trabalhando,
 * ondas baixas e calmas na cor do estado; pronto, erro e aviso, as ondas
 * assentam numa linha na cor do estado e o texto fala.
 *
 * Escura: a pílula azul-noite de sempre, com as ondas acesas por dentro (a
 * crista mais clara, o meio translúcido, como vidro). Clara: pílula branca
 * opaca, e as ondas em tons mais profundos da mesma família: as
 * vizinhas passam pela regra da cápsula clara (CapsuleTokens.adapt: mesmo
 * matiz, luminosidade até 3,2:1 sobre o branco), a variação de trás é a cor
 * escurecida em vez de clareada, e a crista é a própria cor, não uma mais
 * clara. Clarear no branco faria pastel lavado; no claro, o brilho vira cor.
 * Halo e luz interna ficam mais leves: no claro, brilho forte é névoa.
 *
 * Grade de pixels: toda medida passa por px(). As curvas das ondas são
 * contínuas (elas se mexem a cada quadro, e pontos na grade fariam a curva
 * tremer); a linha assentada e o texto ficam na grade.
 *
 * Tudo é forma e gradiente (QtQuick.Shapes): o renderizador por software
 * desenha igual, sem MultiEffect. Um FrameAnimation só move o relógio e o
 * nível; os pontos saem de ligações que dependem dele.
 */
CapsuleStyle {
    id: s

    designWidth: 380
    designHeight: 64

    // ---- Paleta -----------------------------------------------------------
    // Com a cor "Branco" o matiz vem -1 (cor sem matiz): cai num azul neutro
    // e a saturação zera, para as vizinhas também saírem brancas (no claro, o
    // Branco já chega grafite, e as vizinhas saem grafite também).
    readonly property real hue: s.accent.hslHue < 0 ? 0.62 : s.accent.hslHue
    readonly property real sat: s.accent.hslSaturation < 0.12 ? 0 : Math.max(0.8, s.accent.hslSaturation)
    readonly property real lum: Math.max(0.6, Math.min(0.68, s.accent.hslLightness))
    // Vizinhas a ±0,11 de volta: perto de 0,07 as quatro se fundiam num
    // cinza-azulado; aqui a sobreposição ainda lê como uma família só.
    // A de índice 1 é a variação de trás: mais clara no escuro (luz), mais
    // profunda no claro (tinta); clarear sobre o branco a apagaria.
    readonly property var baseColors: [
        s.accent,
        s.dark ? Qt.lighter(s.accent, 1.3) : Qt.darker(s.accent, 1.3),
        s.onBody(Qt.hsla((s.hue + 0.11) % 1, s.sat, s.lum, 1)),
        s.onBody(Qt.hsla((s.hue + 0.89) % 1, s.sat, s.lum, 1))
    ]
    /// Uma cor derivada que precisa ler sobre o corpo: no escuro, a de hoje;
    /// no claro, a regra da cápsula clara.
    function onBody(c) {
        return s.dark ? c : Qt.color(Tokens.adapt(c, false))
    }
    /// Fora da gravação, as ondas tomam a cor do estado (0 = cores da
    /// cápsula, 1 = tone).
    property real toneMix: s.listening ? 0 : 1
    Behavior on toneMix { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    /// Pronto, erro e aviso: as ondas assentam na linha.
    readonly property bool settled: s.success || s.error || s.notice
    property real calm: s.settled ? 1 : 0
    Behavior on calm { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }

    function blend(a, b, k) {
        return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1)
    }
    /// A variação de trás, na cor do estado.
    readonly property color toneAlt: s.dark ? Qt.lighter(s.tone, 1.3) : Qt.darker(s.tone, 1.3)
    function waveColor(i) {
        return s.blend(s.baseColors[i], i === 1 ? s.toneAlt : s.tone, s.toneMix)
    }
    readonly property color glowColor: s.blend(s.accent, s.tone, s.toneMix)

    /// A crista de cada onda: no escuro, a cor clareada e quase opaca (a luz
    /// pega na borda da lente); no claro, a própria cor, mais opaca.
    function crest(i) {
        const c = s.waveColor(i)
        const a = s.waves[i].a
        return s.dark ? Qt.alpha(Qt.lighter(c, 1.35), Math.min(1, a + 0.3)) : Qt.alpha(c, Math.min(1, a + 0.38))
    }
    /// O miolo da lente, translúcido: as sobreposições continuam lendo.
    function core(i) {
        return Qt.alpha(s.waveColor(i), s.waves[i].a * (s.dark ? 0.45 : 0.5))
    }

    /// A marca do selo: escura sobre os tons claros do tema escuro (e sobre
    /// o âmbar do aviso no claro), branca sobre os tons profundos do claro
    /// (Tokens.onTone).
    readonly property color markInk: Tokens.onTone(s.dark, s.tone)

    // ---- Tempo, fase e nível suavizado --------------------------------------
    property real t: 0
    /// Fase das ondas, integrada quadro a quadro: a velocidade muda com a fase
    /// e com a voz sem dar salto (uma duração trocada no meio da volta só
    /// valeria na volta seguinte).
    property real ph: 0
    /// Nível suavizado: sobe rápido, desce devagar, sem piscar entre sílabas.
    property real lv: 0
    /// Amplitude de 0 a 1, que persegue o alvo da fase.
    property real amp: 0

    function targetAmp(level, time) {
        if (s.recording) {
            return Math.min(0.95, 0.18 + 0.82 * level)
        }
        if (s.preparing) {
            // Abaixo de ~0,1 a lente fica com 1 a 2 px e lê como degrau,
            // não como onda.
            return 0.11 + 0.04 * Math.sin(time * 1.6)
        }
        if (s.working) {
            return 0.15
        }
        return 0
    }

    FrameAnimation {
        running: s.animating
        onTriggered: {
            const dt = Math.min(frameTime, 0.05)
            s.t += dt
            const target = s.recording ? s.level : 0
            s.lv += (target - s.lv) * (target > s.lv ? 0.38 : 0.07)
            const want = s.targetAmp(s.lv, s.t)
            s.amp += (want - s.amp) * (want > s.amp ? 0.3 : 0.09)
            const speed = s.recording ? 1.1 + 3.2 * s.lv : (s.working ? 1.4 : (s.preparing ? 0.3 : 0.5))
            s.ph += dt * speed
        }
    }
    // Parada (miniatura da galeria): um instante bonito e fixo, calculado do
    // nível pedido, sem depender do relógio.
    readonly property real shownT: s.live ? s.t : 2.1
    readonly property real shownPh: s.live ? s.ph : 2.6
    readonly property real shownAmp: s.live ? s.amp : s.targetAmp(s.level, 2.1)

    // Frequência (ciclos na largura), velocidade, fase e peso de cada onda.
    readonly property var waves: [
        { k: 1.55, v: 2.1, p: 0.0, w: 1.0, a: 0.66 },
        { k: 2.9, v: 2.7, p: 5.1, w: 0.6, a: 0.35 },
        { k: 2.25, v: -1.6, p: 1.9, w: 0.85, a: 0.55 },
        { k: 1.2, v: 1.3, p: 3.7, w: 0.75, a: 0.5 }
    ]
    readonly property int points: 60

    /// Os pontos de uma onda: a curva de cima e, de volta, o espelho dela.
    /// Coordenadas contínuas: a curva se mexe a cada quadro.
    function lens(i, w, h, time, phase, amplitude) {
        const wave = s.waves[i]
        const mid = h / 2
        // Na voz cheia a lente do meio chega perto da borda da pílula (o
        // envelope quase nunca casa o pico com a crista do seno: medido no
        // quadro parado, a onda usava só metade da altura com mid − 2).
        const a = (mid + 2 * s.unit) * amplitude * wave.w
        // O "corpo" da onda passeia devagar: a parte mais alta não fica
        // sempre no meio, e cada onda passeia num ritmo.
        const centre = 0.5 + 0.2 * Math.sin(time * (0.33 + 0.11 * i) + i * 1.7)
        const top = []
        const bottom = []
        for (let j = 0; j < s.points; ++j) {
            const u = j / (s.points - 1)
            const taper = Math.pow(Math.sin(Math.PI * u), 1.6)
            const d = (u - centre) / 0.22
            const env = taper * (0.32 + 0.68 * Math.exp(-0.5 * d * d))
            const y = a * env * Math.sin(2 * Math.PI * wave.k * u - phase * wave.v + wave.p)
            top.push(Qt.point(u * w, mid - y))
            bottom.push(Qt.point(u * w, mid + y))
        }
        bottom.reverse()
        return top.concat(bottom)
    }

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.9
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

        // Halo: brilho difuso em volta da pílula, que respira com a voz. O
        // gradiente zera exatamente no círculo de um quadrado, achatado depois
        // na elipse (num retângulo achatado ele acabaria antes de zerar e a
        // borda apareceria reta). Passa 18 px em cima e embaixo: some dentro
        // da folga de 24 px da janela. No claro, metade: luz sobre o branco
        // vira mancha.
        Shape {
            id: halo
            readonly property real d: s.px(200)
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.35 + 0.5 * s.shownAmp + 0.25 * s.calm
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: halo.d / 2
                    centerY: halo.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: halo.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.glowColor, s.dark ? 0.42 : 0.22) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.glowColor, s.dark ? 0.16 : 0.07) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                xScale: (body.width + s.px(56)) / halo.d
                yScale: (body.height + s.px(36)) / halo.d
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

        // Pílula: azul-noite translúcida no escuro, mais clara em cima. No
        // claro, opaca, do branco em cima ao corpo claro dos tokens embaixo:
        // as cores das ondas são adaptadas para 3,2:1 sobre esse corpo, e com
        // 0,97 de opacidade e o fundo em #f3f2fc o acento caía a 2,89:1 sobre
        // papel de parede escuro (medido com tools/design/medir.py).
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
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(0.10, 0.11, 0.17, 0.9) : "#ffffff" }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(0.04, 0.05, 0.09, 0.92) : Tokens.body(false) }
                }
                PathRectangle { width: pill.width; height: pill.height; radius: pill.height / 2 }
            }
        }

        // Luz interna atrás das ondas: na cor delas, mais forte com a voz.
        // Fica dentro da pílula (a elipse cabe na altura útil). No claro é um
        // tingido leve, não névoa: quem dá a cor são as ondas.
        Shape {
            id: inner
            readonly property real d: s.px(100)
            x: field.x + field.width / 2 - d / 2
            y: body.height / 2 - d / 2
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.25 + 0.6 * s.shownAmp + 0.45 * s.calm
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: inner.d / 2
                    centerY: inner.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: inner.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.glowColor, s.dark ? 0.38 : 0.14) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.glowColor, s.dark ? 0.14 : 0.05) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                }
                PathRectangle { width: inner.d; height: inner.d }
            }
            transform: Scale {
                origin.x: inner.d / 2
                origin.y: inner.d / 2
                xScale: (field.width + s.px(24)) / inner.d
                yScale: (body.height - s.px(10)) / inner.d
            }
        }

        // Fio de borda (anel de 1 px físico, regra par-ímpar entre dois
        // retângulos arredondados). Escuro: luz em cima, que quase some
        // embaixo. Claro: um fio de tinta que separa a pílula de um papel de
        // parede branco mesmo sem sombra, na cor das ondas embaixo.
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
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(1, 1, 1, 0.2) : Qt.rgba(0.106, 0.086, 0.251, 0.12) }
                    GradientStop { position: 0.5; color: s.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0.106, 0.086, 0.251, 0.1) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, s.dark ? 0.22 : 0.4) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }

        // ---- As ondas -----------------------------------------------------
        // A largura delas é o que o texto deixa: com mensagem longa, elas
        // encolhem e o texto ganha o espaço.
        Item {
            id: field
            x: s.px(22)
            y: s.px(5)
            height: body.height - s.px(10)
            width: body.width - x - s.px(14) - info.width - s.px(22)
            Behavior on width { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }

            Shape {
                id: waveShape
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                // Assentando, as ondas apagam enquanto a linha acende.
                opacity: 1 - 0.85 * s.calm
                visible: opacity > 0.01

                // Da de trás para a da frente: a variação (índice 1) atrás
                // (na frente, a mais clara lavava as outras num cinza), a cor
                // da cápsula por cima. Sem contorno: nas pontas os oito
                // contornos se empilhavam na linha do meio e viravam um arame
                // branco até a borda. O volume vem do gradiente vertical: a
                // lente acende (ou, no claro, ganha tinta) onde é mais alta e
                // fica translúcida no meio.
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(1) }
                        GradientStop { position: 0.5; color: s.core(1) }
                        GradientStop { position: 0.92; color: s.crest(1) }
                    }
                    PathPolyline { path: s.lens(1, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(3) }
                        GradientStop { position: 0.5; color: s.core(3) }
                        GradientStop { position: 0.92; color: s.crest(3) }
                    }
                    PathPolyline { path: s.lens(3, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(2) }
                        GradientStop { position: 0.5; color: s.core(2) }
                        GradientStop { position: 0.92; color: s.crest(2) }
                    }
                    PathPolyline { path: s.lens(2, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: s.crest(0) }
                        GradientStop { position: 0.5; color: s.core(0) }
                        GradientStop { position: 0.92; color: s.crest(0) }
                    }
                    PathPolyline { path: s.lens(0, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
            }

            // A linha do meio: um fio discreto que costura as ondas enquanto
            // grava; assentando, vira a linha na cor do estado. Parada, tem
            // altura e posição inteiras (2 px, assentada 3 px, na escala 1);
            // só a transição entre as duas é contínua.
            Shape {
                id: beam
                readonly property real exact: (2 + s.calm) * s.unit
                width: parent.width
                height: s.calm <= 0 ? s.px(2) : (s.calm >= 1 ? s.px(3) : exact)
                y: Math.round((parent.height - height) / 2)
                preferredRendererType: Shape.CurveRenderer
                opacity: 0.4 + 0.6 * s.calm
                ShapePath {
                    strokeColor: "transparent"
                    // Escuro: luz que clareia no meio. Claro: a própria cor,
                    // cheia no meio (clarear sobre o branco a apagaria).
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: beam.width
                        y2: 0
                        GradientStop { position: 0; color: Qt.alpha(s.glowColor, 0) }
                        GradientStop { position: 0.22; color: s.dark ? Qt.alpha(Qt.lighter(s.glowColor, 1.25), 0.45) : Qt.alpha(s.glowColor, 0.5) }
                        GradientStop { position: 0.5; color: s.dark ? Qt.lighter(s.glowColor, 1.5) : s.glowColor }
                        GradientStop { position: 0.78; color: s.dark ? Qt.alpha(Qt.lighter(s.glowColor, 1.25), 0.45) : Qt.alpha(s.glowColor, 0.5) }
                        GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                    }
                    PathRectangle { width: beam.width; height: beam.height; radius: beam.height / 2 }
                }
            }
            // Bainha de luz em volta da linha assentada (elipse achatada, que
            // zera no próprio contorno). No claro, mais leve.
            Shape {
                id: sheath
                readonly property real d: s.px(60)
                x: parent.width / 2 - d / 2
                y: parent.height / 2 - d / 2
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
                        GradientStop { position: 0; color: Qt.alpha(s.tone, s.dark ? 0.55 : 0.26) }
                        GradientStop { position: 0.4; color: Qt.alpha(s.tone, s.dark ? 0.2 : 0.09) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: sheath.d; height: sheath.d }
                }
                transform: Scale {
                    origin.x: sheath.d / 2
                    origin.y: sheath.d / 2
                    xScale: field.width * 0.95 / sheath.d
                    yScale: s.px(16) / sheath.d
                }
            }
        }

        // ---- O texto, à direita -------------------------------------------
        Row {
            id: info
            anchors.right: parent.right
            anchors.rightMargin: s.px(22)
            // Na grade: centrar pela âncora daria meio pixel com corpo de
            // altura ímpar (Grande: 77 px).
            y: Math.round((body.height - height) / 2)
            spacing: s.px(8)
            /// O que sobra para o texto depois de um mínimo para as ondas.
            readonly property real room: body.width - field.x - s.px(14) - s.px(22) - s.px(s.settled ? 64 : 110) - (glyph.visible ? glyph.width + spacing : 0)

            // Selo do estado: círculo na cor dele com a marca. Forma, não
            // Rectangle (o renderizador por software o faria octogonal).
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
                color: s.error ? Tokens.inkError(s.dark) : Tokens.ink(s.dark)
                font.pixelSize: s.px(14)
                font.weight: Font.DemiBold
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
