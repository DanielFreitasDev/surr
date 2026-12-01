import QtQuick
import QtQuick.Shapes

/*
 * Onda: ondas que respiram com a sua voz, no espírito dos assistentes de voz
 * de hoje. Quatro ondas translúcidas se sobrepõem numa pílula escura, cada
 * uma com frequência, fase e velocidade próprias, em cores nascidas da cor
 * da cápsula (ela, uma versão mais clara e as duas vizinhas no círculo de
 * cores). Elas se encontram nas pontas e crescem no meio, onde a voz está.
 *
 * Cada onda é uma corrente de "lentes": a curva de cima vai, o espelho dela
 * volta, e o polígono fecha nos cruzamentos com a linha do meio. Com fases
 * diferentes, as lentes de uma onda caem entre as das outras, e o conjunto
 * parece um fio de luz que vibra.
 *
 * Fases: preparando, as ondas quase paradas, respirando; gravando, a
 * amplitude segue o nível suavizado (sobe rápido, desce devagar); trabalhando,
 * ondas baixas e calmas na cor do estado; pronto, erro e aviso, as ondas
 * assentam numa linha luminosa na cor do estado e o texto fala.
 *
 * Tudo é forma e gradiente (QtQuick.Shapes): o renderizador por software
 * desenha igual, sem MultiEffect. Um FrameAnimation só move o relógio e o
 * nível; os pontos saem de ligações que dependem dele.
 */
CapsuleStyle {
    id: s

    implicitWidth: 380
    implicitHeight: 64

    // ---- Paleta -----------------------------------------------------------
    // Com a cor "Branco" o matiz vem -1 (cor sem matiz): cai num azul neutro
    // e a saturação zera, para as vizinhas também saírem brancas.
    readonly property real hue: s.accent.hslHue < 0 ? 0.62 : s.accent.hslHue
    readonly property real sat: s.accent.hslSaturation < 0.12 ? 0 : Math.max(0.8, s.accent.hslSaturation)
    readonly property real lum: Math.max(0.6, Math.min(0.68, s.accent.hslLightness))
    // Vizinhas a ±0,11 de volta: perto de 0,07 as quatro se fundiam num
    // cinza-azulado; aqui a sobreposição ainda lê como uma família só.
    readonly property var baseColors: [
        s.accent,
        Qt.lighter(s.accent, 1.3),
        Qt.hsla((s.hue + 0.11) % 1, s.sat, s.lum, 1),
        Qt.hsla((s.hue + 0.89) % 1, s.sat, s.lum, 1)
    ]
    /// Fora da gravação, as ondas tomam a cor do estado (0 = cores da
    /// cápsula, 1 = tone).
    property real toneMix: s.listening ? 0 : 1
    Behavior on toneMix { NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }
    /// Pronto, erro e aviso: as ondas assentam na linha luminosa.
    readonly property bool settled: s.success || s.error || s.notice
    property real calm: s.settled ? 1 : 0
    Behavior on calm { NumberAnimation { duration: 380; easing.type: Easing.OutCubic } }

    function blend(a, b, k) {
        return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1)
    }
    function waveColor(i) {
        return s.blend(s.baseColors[i], i === 1 ? Qt.lighter(s.tone, 1.3) : s.tone, s.toneMix)
    }
    readonly property color glowColor: s.blend(s.accent, s.tone, s.toneMix)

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
    function lens(i, w, h, time, phase, amplitude) {
        const wave = s.waves[i]
        const mid = h / 2
        // Na voz cheia a lente do meio chega perto da borda da pílula (o
        // envelope quase nunca casa o pico com a crista do seno: medido no
        // quadro parado, a onda usava só metade da altura com mid − 2).
        const a = (mid + 2) * amplitude * wave.w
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
            y: s.shown ? 0 : 6
            Behavior on y { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 280; easing.type: Easing.OutBack; easing.overshoot: 1.4 } }

        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -5; duration: 55 }
            NumberAnimation { target: shake; property: "x"; to: 4; duration: 70 }
            NumberAnimation { target: shake; property: "x"; to: -2; duration: 70 }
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
        // da folga de 24 px da janela.
        Shape {
            id: halo
            readonly property real d: 200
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
                    GradientStop { position: 0; color: Qt.alpha(s.glowColor, 0.42) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.glowColor, 0.16) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                xScale: (body.width + 56) / halo.d
                yScale: (body.height + 36) / halo.d
            }
        }

        // Sombra curta, para descolar do papel de parede claro.
        Shape {
            anchors.fill: parent
            anchors.topMargin: 6
            anchors.bottomMargin: -9
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height + 3
                    GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0) }
                    GradientStop { position: 0.8; color: Qt.rgba(0, 0, 0, 0.3) }
                    GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0) }
                }
                PathRectangle { width: body.width - 24; height: body.height + 3; radius: (body.height + 3) / 2 }
            }
        }

        // Pílula: azul-noite translúcida, mais clara em cima.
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
                    GradientStop { position: 0; color: Qt.rgba(0.10, 0.11, 0.17, 0.9) }
                    GradientStop { position: 1; color: Qt.rgba(0.04, 0.05, 0.09, 0.92) }
                }
                PathRectangle { width: pill.width; height: pill.height; radius: pill.height / 2 }
            }
        }

        // Brilho interno atrás das ondas: na cor delas, mais forte com a voz.
        // Fica dentro da pílula (a elipse cabe na altura útil).
        Shape {
            id: inner
            readonly property real d: 100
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
                    GradientStop { position: 0; color: Qt.alpha(s.glowColor, 0.38) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.glowColor, 0.14) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                }
                PathRectangle { width: inner.d; height: inner.d }
            }
            transform: Scale {
                origin.x: inner.d / 2
                origin.y: inner.d / 2
                xScale: (field.width + 24) / inner.d
                yScale: (body.height - 10) / inner.d
            }
        }

        // Fio de luz na borda: claro em cima, quase some embaixo (anel pela
        // regra par-ímpar entre dois retângulos arredondados).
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
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.2) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.06) }
                    GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0.22) }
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
            x: 22
            y: 5
            height: body.height - 10
            width: body.width - x - 14 - info.width - 22
            Behavior on width { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }

            Shape {
                id: waveShape
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                // Assentando, as ondas apagam enquanto a linha acende.
                opacity: 1 - 0.85 * s.calm
                visible: opacity > 0.01

                // Da de trás para a da frente: a mais clara atrás (na frente ela
                // lavava as outras num cinza), a cor da cápsula por cima.
                // Sem contorno: nas pontas os oito contornos se empilhavam na
                // linha do meio e viravam um arame branco até a borda. O volume
                // vem do gradiente vertical: a lente acende onde é mais alta e
                // fica translúcida no meio, como vidro.
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: field.height
                        GradientStop { position: 0.08; color: Qt.alpha(Qt.lighter(s.waveColor(1), 1.35), Math.min(1, s.waves[1].a + 0.3)) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.waveColor(1), s.waves[1].a * 0.45) }
                        GradientStop { position: 0.92; color: Qt.alpha(Qt.lighter(s.waveColor(1), 1.35), Math.min(1, s.waves[1].a + 0.3)) }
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
                        GradientStop { position: 0.08; color: Qt.alpha(Qt.lighter(s.waveColor(3), 1.35), Math.min(1, s.waves[3].a + 0.3)) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.waveColor(3), s.waves[3].a * 0.45) }
                        GradientStop { position: 0.92; color: Qt.alpha(Qt.lighter(s.waveColor(3), 1.35), Math.min(1, s.waves[3].a + 0.3)) }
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
                        GradientStop { position: 0.08; color: Qt.alpha(Qt.lighter(s.waveColor(2), 1.35), Math.min(1, s.waves[2].a + 0.3)) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.waveColor(2), s.waves[2].a * 0.45) }
                        GradientStop { position: 0.92; color: Qt.alpha(Qt.lighter(s.waveColor(2), 1.35), Math.min(1, s.waves[2].a + 0.3)) }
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
                        GradientStop { position: 0.08; color: Qt.alpha(Qt.lighter(s.waveColor(0), 1.35), Math.min(1, s.waves[0].a + 0.3)) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.waveColor(0), s.waves[0].a * 0.45) }
                        GradientStop { position: 0.92; color: Qt.alpha(Qt.lighter(s.waveColor(0), 1.35), Math.min(1, s.waves[0].a + 0.3)) }
                    }
                    PathPolyline { path: s.lens(0, field.width, field.height, s.shownT, s.shownPh, s.shownAmp) }
                }
            }

            // A linha do meio: um fio discreto que costura as ondas enquanto
            // grava; assentando, vira a linha luminosa na cor do estado.
            Shape {
                id: beam
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: 2 + 1 * s.calm
                preferredRendererType: Shape.CurveRenderer
                opacity: 0.4 + 0.6 * s.calm
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: beam.width
                        y2: 0
                        GradientStop { position: 0; color: Qt.alpha(s.glowColor, 0) }
                        GradientStop { position: 0.22; color: Qt.alpha(Qt.lighter(s.glowColor, 1.25), 0.45) }
                        GradientStop { position: 0.5; color: Qt.lighter(s.glowColor, 1.5) }
                        GradientStop { position: 0.78; color: Qt.alpha(Qt.lighter(s.glowColor, 1.25), 0.45) }
                        GradientStop { position: 1; color: Qt.alpha(s.glowColor, 0) }
                    }
                    PathRectangle { width: beam.width; height: beam.height; radius: beam.height / 2 }
                }
            }
            // Bainha de luz em volta da linha assentada (elipse achatada, que
            // zera no próprio contorno).
            Shape {
                id: sheath
                readonly property real d: 60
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
                        GradientStop { position: 0; color: Qt.alpha(s.tone, 0.55) }
                        GradientStop { position: 0.4; color: Qt.alpha(s.tone, 0.2) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: sheath.d; height: sheath.d }
                }
                transform: Scale {
                    origin.x: sheath.d / 2
                    origin.y: sheath.d / 2
                    xScale: field.width * 0.95 / sheath.d
                    yScale: 16 / sheath.d
                }
            }
        }

        // ---- O texto, à direita -------------------------------------------
        Row {
            id: info
            anchors.right: parent.right
            anchors.rightMargin: 22
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            /// O que sobra para o texto depois de um mínimo para as ondas.
            readonly property real room: body.width - field.x - 14 - 22 - (s.settled ? 64 : 110) - (glyph.visible ? glyph.width + spacing : 0)

            // Selo do estado: círculo na cor dele com a marca. Forma, não
            // Rectangle (o renderizador por software o faria octogonal).
            Item {
                id: glyph
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 18
                visible: s.settled
                scale: s.settled ? 1 : 0.4
                Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutBack } }
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: 6
                            centerY: 5
                            focalX: 6
                            focalY: 5
                            centerRadius: 15
                            GradientStop { position: 0; color: Qt.lighter(s.tone, 1.4) }
                            GradientStop { position: 1; color: s.tone }
                        }
                        PathRectangle { width: 18; height: 18; radius: 9 }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -0.5
                    text: s.success ? "✓" : (s.error ? "!" : "i")
                    color: "#ffffff"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            Text {
                id: caption
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(implicitWidth, info.room))
                text: s.label
                color: s.error ? "#ffbdc6" : "#f3f5ff"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
