import QtQuick
import QtQuick.Shapes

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
 * Tudo é Rectangle sem gradiente e forma (QtQuick.Shapes): o renderizador por
 * software desenha igual, sem MultiEffect. Um FrameAnimation só recalcula as
 * alturas e os picos.
 */
CapsuleStyle {
    id: s

    implicitWidth: 480
    implicitHeight: 60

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
    function blend(a, b, k) {
        return Qt.rgba(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1)
    }
    /// 0 = arco-íris, 1 = a cor do estado.
    property real toneMix: s.listening ? 0 : 1
    Behavior on toneMix { NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }
    readonly property bool settled: s.success || s.error || s.notice
    /// Pronto, erro e aviso: as barras assentam na linha.
    property real calm: s.settled ? 1 : 0
    Behavior on calm { NumberAnimation { duration: 360; easing.type: Easing.OutCubic } }
    /// O brilho que varre, aceso só enquanto trabalha.
    property real sweepOn: s.working ? 1 : 0
    Behavior on sweepOn { NumberAnimation { duration: 300 } }

    function barColor(u) {
        const base = s.blend(s.rainbow(u), s.tone, s.toneMix * 0.88)
        if (s.sweepOn <= 0.001) {
            return base
        }
        const d = (u - s.shownSweep) / 0.09
        return s.blend(base, Qt.lighter(s.tone, 1.7), 0.75 * s.sweepOn * Math.exp(-d * d))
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
            y: s.shown ? 0 : 6
            Behavior on y { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 280; easing.type: Easing.OutBack; easing.overshoot: 1.3 } }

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

        // Halo na cor da cápsula (ou do estado). O gradiente zera no círculo
        // de um quadrado, achatado depois na elipse: num retângulo achatado
        // ele acabaria antes de zerar e a borda apareceria reta. Passa 16 px
        // em cima e embaixo, dentro da folga de 24 px da janela.
        Shape {
            id: halo
            readonly property real d: 200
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
                    GradientStop { position: 0; color: Qt.alpha(s.blend(s.rainbow(0.35), s.tone, s.toneMix), 0.34) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.blend(s.rainbow(0.35), s.tone, s.toneMix), 0.12) }
                    GradientStop { position: 1; color: Qt.alpha(s.blend(s.rainbow(0.35), s.tone, s.toneMix), 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                xScale: (body.width + 50) / halo.d
                yScale: (body.height + 32) / halo.d
            }
        }

        // Sombra curta, para descolar do papel de parede claro.
        Shape {
            anchors.fill: parent
            anchors.topMargin: 6
            anchors.bottomMargin: -9
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height + 3
                    GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0) }
                    GradientStop { position: 0.8; color: Qt.rgba(0, 0, 0, 0.34) }
                    GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0) }
                }
                PathRectangle { width: body.width - 28; height: body.height + 3; radius: (body.height + 3) / 2 }
            }
        }

        // Pílula quase preta: o arco-íris precisa de fundo escuro para brilhar.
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
                    GradientStop { position: 0; color: Qt.rgba(0.075, 0.075, 0.1, 0.95) }
                    GradientStop { position: 1; color: Qt.rgba(0.03, 0.03, 0.045, 0.96) }
                }
                PathRectangle { width: pill.width; height: pill.height; radius: pill.height / 2 }
            }
        }

        // Luz de fundo das barras: três manchas nas cores do trecho do
        // arco-íris embaixo delas, mais fortes com a voz. Cada uma cabe na
        // altura útil da pílula (elipse que zera no próprio contorno).
        Repeater {
            model: 3
            Shape {
                id: backlight
                required property int index
                readonly property real d: 100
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
                        GradientStop { position: 0; color: Qt.alpha(s.rainbow(backlight.u), 0.3) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.rainbow(backlight.u), 0.1) }
                        GradientStop { position: 1; color: Qt.alpha(s.rainbow(backlight.u), 0) }
                    }
                    PathRectangle { width: backlight.d; height: backlight.d }
                }
                transform: Scale {
                    origin.x: backlight.d / 2
                    origin.y: backlight.d / 2
                    xScale: field.width * 0.42 / backlight.d
                    yScale: (body.height - 12) / backlight.d
                }
            }
        }

        // O brilho que varre enquanto trabalha (acompanha a corcova das barras).
        Shape {
            id: sweeper
            readonly property real d: 100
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
                    GradientStop { position: 0; color: Qt.alpha(s.tone, 0.45) }
                    GradientStop { position: 0.45; color: Qt.alpha(s.tone, 0.15) }
                    GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                }
                PathRectangle { width: sweeper.d; height: sweeper.d }
            }
            transform: Scale {
                origin.x: sweeper.d / 2
                origin.y: sweeper.d / 2
                xScale: 120 / sweeper.d
                yScale: (body.height - 14) / sweeper.d
            }
        }

        // Fio de borda: na gravação, o próprio arco-íris passando embaixo; fora
        // dela, a cor do estado. Anel pela regra par-ímpar.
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
                    GradientStop { position: 0.1; color: Qt.alpha(s.blend(s.rainbow(0), s.tone, s.toneMix), 0.32) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.blend(s.rainbow(0.45), s.tone, s.toneMix), 0.32) }
                    GradientStop { position: 0.9; color: Qt.alpha(s.blend(s.rainbow(0.9), s.tone, s.toneMix), 0.32) }
                }
                PathRectangle { width: rim.width; height: rim.height; radius: rim.height / 2 }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
            }
        }
        // Reflexo de cima: o vidro pega luz.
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
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.08) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height * 0.5; topLeftRadius: (body.height - 2) / 2; topRightRadius: (body.height - 2) / 2 }
            }
        }

        // ---- As barras ----------------------------------------------------
        // A largura é o que o texto deixa: com mensagem longa, o espectro
        // (já recolhido na linha) encolhe e o texto ganha o espaço.
        Item {
            id: field
            x: 26
            y: 6
            height: body.height - 12
            width: body.width - x - 14 - info.width - 22
            Behavior on width { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }

            readonly property real mid: height / 2
            /// Meia altura máxima da barra de cima (o reflexo é mais curto).
            readonly property real reach: mid - 4
            readonly property real slot: width / s.count
            readonly property real barWidth: Math.min(3, Math.max(1.5, slot * 0.42))

            Repeater {
                model: s.count
                Item {
                    id: bar
                    required property int index
                    readonly property real u: index / (s.count - 1)
                    readonly property color hueColor: s.barColor(u)
                    readonly property real level: s.shownBands[index] || 0
                    readonly property real peak: s.shownPeaks[index] || 0
                    readonly property real px: Math.max(1, level * field.reach)

                    // Pixel inteiro: no renderizador por software, barra de 3 px
                    // em posição fracionária sai ora com 3, ora com 4 px.
                    x: Math.round(index * field.slot + (field.slot - width) / 2)
                    width: field.barWidth
                    height: field.height
                    opacity: 1 - s.calm
                    visible: opacity > 0.01

                    // De cima: a barra; o meio-pixel de folga marca o horizonte.
                    Rectangle {
                        width: parent.width
                        radius: width / 2
                        y: field.mid - 0.5 - bar.px
                        height: bar.px
                        color: bar.hueColor
                    }
                    // De baixo: o reflexo, mais curto e apagado.
                    Rectangle {
                        width: parent.width
                        radius: width / 2
                        y: field.mid + 0.5
                        height: Math.max(1, bar.px * 0.8)
                        color: bar.hueColor
                        opacity: 0.38
                    }
                    // Picos: só na gravação, onde contam a história da voz.
                    Rectangle {
                        width: parent.width
                        height: 2
                        radius: 1
                        y: field.mid - 0.5 - Math.max(bar.px, bar.peak * field.reach) - 3.5
                        color: Qt.lighter(bar.hueColor, 1.35)
                        opacity: s.recording && bar.peak > 0.06 ? 0.95 : 0
                        Behavior on opacity { NumberAnimation { duration: 200 } }
                    }
                    Rectangle {
                        width: parent.width
                        height: 1.5
                        radius: 0.75
                        y: field.mid + 0.5 + Math.max(bar.px, bar.peak * field.reach) * 0.8 + 2.5
                        color: bar.hueColor
                        opacity: s.recording && bar.peak > 0.06 ? 0.32 : 0
                        Behavior on opacity { NumberAnimation { duration: 200 } }
                    }
                }
            }

            // A linha em que as barras assentam: fina, na cor do estado, que
            // some nas pontas; e uma bainha de luz em volta dela.
            Shape {
                id: sheath
                readonly property real d: 60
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
                        GradientStop { position: 0; color: Qt.alpha(s.tone, 0.5) }
                        GradientStop { position: 0.4; color: Qt.alpha(s.tone, 0.18) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: sheath.d; height: sheath.d }
                }
                transform: Scale {
                    origin.x: sheath.d / 2
                    origin.y: sheath.d / 2
                    xScale: field.width / sheath.d
                    yScale: 14 / sheath.d
                }
            }
            Shape {
                id: line
                width: parent.width
                height: 2
                y: field.mid - 1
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
                        GradientStop { position: 0.25; color: Qt.alpha(Qt.lighter(s.tone, 1.2), 0.8) }
                        GradientStop { position: 0.5; color: Qt.lighter(s.tone, 1.45) }
                        GradientStop { position: 0.75; color: Qt.alpha(Qt.lighter(s.tone, 1.2), 0.8) }
                        GradientStop { position: 1; color: Qt.alpha(s.tone, 0) }
                    }
                    PathRectangle { width: line.width; height: line.height; radius: 1 }
                }
            }
        }

        // ---- O texto, na ponta direita ----------------------------------------
        Row {
            id: info
            anchors.right: parent.right
            anchors.rightMargin: 22
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            /// O que sobra para o texto depois de um mínimo para o espectro.
            readonly property real room: body.width - field.x - 14 - 22 - (s.settled ? 60 : 140) - (glyph.visible ? glyph.width + spacing : 0)

            // Selo do estado: forma, não Rectangle (o renderizador por software
            // faria o círculo pequeno octogonal).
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
                // O tempo é discreto (pequeno, levemente apagado): quem fala é
                // o espectro. Mensagem tem tamanho de leitura.
                color: s.error ? "#ffbdc6" : (s.recording ? "#c9cbd6" : "#f3f4f8")
                font.pixelSize: s.recording ? 12 : 13
                font.weight: Font.DemiBold
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
