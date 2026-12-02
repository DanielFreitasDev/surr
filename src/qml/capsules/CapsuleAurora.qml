import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Aurora: a cara do surr. Vidro, borda em gradiente que gira devagar, brilho
 * que respira com a voz e 28 barras numa onda que corre, nas cores da marca
 * (coral → orquídea → turquesa).
 *
 * Escura: o vidro escuro de sempre. Clara: vidro branco fosco com o mesmo
 * anel; as cores do anel, da onda e do orbe passam pela regra da cápsula
 * clara (CapsuleTokens.adapt: mesmo matiz, luminosidade até 3,2:1 sobre o
 * branco), senão o turquesa e o coral sumiriam. A aura e a sombra ficam mais
 * leves: no claro, brilho forte vira mancha.
 *
 * Com outra cor escolhida, o gradiente nasce dela (mais clara → ela → vizinha
 * no círculo de cores), para a escolha do usuário mandar no visual inteiro.
 *
 * Tudo é forma e gradiente (QtQuick.Shapes): aparece igual no renderizador
 * por software, sem MultiEffect. Medidas por px(); as barras ao vivo têm
 * altura contínua (a onda corre a cada quadro, e degraus de pixel fariam ela
 * tremer), e paradas (miniatura, janela inativa) ficam na grade.
 */
CapsuleStyle {
    id: s

    designWidth: 344
    designHeight: 60

    // ---- Paleta -----------------------------------------------------------
    /// A cor da marca, no tema (a escolha chega já adaptada ao tema).
    readonly property bool brand: Qt.colorEqual(s.accent, Tokens.adapt(Styles.find("aurora").accent, s.dark))
    readonly property color c1: Tokens.adapt(brand ? "#ff7a8a" : Qt.lighter(s.accent, 1.45), s.dark)
    readonly property color c2: s.accent
    readonly property color c3: Tokens.adapt(brand ? "#2fd6c6" : Qt.hsla((s.accent.hslHue + 0.12) % 1, Math.min(1, s.accent.hslSaturation + 0.1), Math.min(0.72, s.accent.hslLightness + 0.06), 1), s.dark)
    /// Fora da gravação, o anel e o orbe tomam a cor do estado.
    readonly property bool byTone: s.working || s.success || s.error || s.notice
    readonly property color ringA: byTone ? Tokens.adapt(Qt.lighter(s.tone, 1.3), s.dark) : c1
    readonly property color ringB: byTone ? s.tone : c2
    readonly property color ringC: byTone ? Qt.darker(s.tone, 1.25) : c3

    function waveColor(t) {
        return t < 0.5 ? Styles.mix(s.c1, s.c2, t * 2) : Styles.mix(s.c2, s.c3, (t - 0.5) * 2)
    }

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: a onda não pisca entre sílabas.
    property real lv: 0
    /// Ângulo do gradiente da borda. Gira num relógio só, com a velocidade da
    /// fase: mudar a duração de uma animação em curso só valeria na volta
    /// seguinte.
    property real spin: 35
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.listening ? s.level : 0
            const k = target > s.lv ? 0.35 : 0.08
            s.lv += (target - s.lv) * k
            const speed = s.working ? 230 : (s.listening ? 80 + 160 * s.lv : 45)
            s.spin = (s.spin + frameTime * speed) % 360
        }
    }
    // Parada (miniatura): um instante bonito e fixo da onda.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3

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

        // Aura: brilho difuso por baixo, que respira com a voz. O gradiente
        // é desenhado num círculo (zera exatamente na borda dele) e o círculo
        // é achatado na elipse: numa forma achatada o gradiente circular
        // acabaria antes de se apagar, e a borda da forma apareceria reta.
        Shape {
            id: aura
            readonly property real d: s.px(200)
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: (s.dark ? 0.6 : 0.4) + s.shownLevel * (s.dark ? 0.4 : 0.3)
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: aura.d / 2
                    centerY: aura.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: aura.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.ringB, 0.5) }
                    GradientStop { position: 0.55; color: Qt.alpha(s.ringB, 0.22) }
                    GradientStop { position: 1; color: Qt.alpha(s.ringB, 0) }
                }
                PathRectangle { width: aura.d; height: aura.d }
            }
            transform: Scale {
                origin.x: aura.d / 2
                origin.y: aura.d / 2
                xScale: (body.width + s.px(90)) / aura.d
                yScale: (body.height + s.px(44)) / aura.d
            }
        }

        // Sombra em duas camadas, uma luz só, de cima, como a da Clássica e
        // a da Ilha: a ambiente (larga e leve) e a de contato (curta e
        // firme), com os valores e a cor de CapsuleTokens. Corpo
        // transparente: a pílula deixa passar um pouco do que está atrás, e
        // um corpo opaco por baixo trocaria esse fundo pela cor dele. Antes,
        // uma faixa com gradiente só vertical e lados retos, que se lia como
        // uma laje sob a pílula (revisão "olho fresco" da 0.7). Só existe com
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

        // O vidro.
        Shape {
            id: glass
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: glass.height
                    GradientStop { position: 0; color: s.dark ? Qt.rgba(0.11, 0.09, 0.18, 0.94) : Qt.rgba(1, 1, 1, 0.95) }
                    GradientStop { position: 1; color: s.dark ? Qt.rgba(0.05, 0.05, 0.10, 0.95) : Qt.rgba(0.957, 0.949, 0.992, 0.96) }
                }
                PathRectangle { width: glass.width; height: glass.height; radius: glass.height / 2 }
            }
        }
        // Reflexo de cima: o vidro pega luz. A forma é a pílula inteira (um
        // pouco para dentro) e quem para na metade é o gradiente: um retângulo
        // de meia altura teria o raio do canto cortado pela metade da altura
        // (o PathRectangle limita) e vazaria para fora da curva da pílula,
        // numa cunha clara no canto de cima.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height * 0.55
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, s.dark ? 0.07 : 0.7) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle {
                    x: 1.5 * s.unit
                    y: 1.5 * s.unit
                    width: body.width - 3 * s.unit
                    height: body.height - 3 * s.unit
                    radius: (body.height - 3 * s.unit) / 2
                }
            }
        }

        // Borda em gradiente que gira: o anel é a diferença entre dois
        // retângulos arredondados (regra par-ímpar).
        Shape {
            id: ring
            readonly property real w: 1.6 * s.unit
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillRule: ShapePath.OddEvenFill
                fillGradient: ConicalGradient {
                    centerX: ring.width / 2
                    centerY: ring.height / 2
                    angle: s.spin
                    GradientStop { position: 0; color: s.ringA }
                    GradientStop { position: 0.33; color: s.ringB }
                    GradientStop { position: 0.66; color: s.ringC }
                    GradientStop { position: 1; color: s.ringA }
                }
                PathRectangle { width: ring.width; height: ring.height; radius: ring.height / 2 }
                PathRectangle {
                    x: ring.w
                    y: ring.w
                    width: ring.width - 2 * ring.w
                    height: ring.height - 2 * ring.w
                    radius: (ring.height - 2 * ring.w) / 2
                }
            }
        }

        // ---- Conteúdo -----------------------------------------------------
        // Orbe à esquerda: o estado em uma bolinha.
        Item {
            id: orb
            x: s.px(18)
            anchors.verticalCenter: parent.verticalCenter
            width: s.px(24)
            height: width

            Shape {
                id: halo
                readonly property real d: s.px(44)
                anchors.centerIn: parent
                width: d
                height: d
                preferredRendererType: Shape.CurveRenderer
                opacity: s.listening ? 0.5 + s.shownLevel * 0.5 : 0.45
                scale: s.listening ? 0.85 + s.shownLevel * 0.35 : 0.8
                Behavior on scale { NumberAnimation { duration: 120 } }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: halo.d / 2
                        centerY: halo.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: halo.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.ringB, s.dark ? 0.55 : 0.4) }
                        GradientStop { position: 1; color: Qt.alpha(s.ringB, 0) }
                    }
                    PathRectangle { width: halo.d; height: halo.d; radius: halo.d / 2 }
                }
            }
            // Núcleo: forma, não Rectangle com gradiente (que o renderizador
            // por software desenha octogonal nesse tamanho).
            Shape {
                id: core
                readonly property real d: s.px(14)
                anchors.centerIn: parent
                width: d
                height: d
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: core.d * 0.36
                        centerY: core.d * 0.32
                        focalX: centerX
                        focalY: centerY
                        centerRadius: core.d * 0.79
                        GradientStop { position: 0; color: Qt.lighter(s.ringB, 1.45) }
                        GradientStop { position: 1; color: s.ringB }
                    }
                    PathRectangle { width: core.d; height: core.d; radius: core.d / 2 }
                }
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                scale: s.success || s.error || s.notice ? 1.45 : 1
                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -0.5 * s.unit
                    visible: s.success || s.error || s.notice
                    text: s.success ? "✓" : (s.error ? "!" : "i")
                    // No escuro o tom é claro e o branco não lê (1,8:1 no
                    // turquesa de pronto): o sinal vai na tinta que lê sobre
                    // o tom (no claro, branco, menos no âmbar do aviso).
                    color: Tokens.onTone(s.dark, s.tone)
                    font.pixelSize: s.px(9)
                    font.bold: true
                }
            }
            // Preparando: um arco gira em volta do orbe.
            Shape {
                id: arc
                readonly property real d: s.px(24)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.preparing || s.working
                preferredRendererType: Shape.CurveRenderer
                RotationAnimation on rotation {
                    running: (s.preparing || s.working) && s.animating
                    from: 0
                    to: 360
                    duration: 900
                    loops: Animation.Infinite
                }
                ShapePath {
                    strokeColor: s.ringA
                    strokeWidth: 1.8 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 1.5 * s.unit
                        radiusY: radiusX
                        startAngle: 0
                        sweepAngle: 240
                    }
                }
            }
        }

        // A onda: 28 barras espelhadas em volta da linha do meio, que seguem
        // a voz. Fora da gravação ela se recolhe e some, e o texto ocupa o
        // lugar (o orbe e o anel contam o que está acontecendo).
        Row {
            id: wave
            x: s.px(54)
            anchors.verticalCenter: parent.verticalCenter
            height: s.even(34)
            spacing: s.px(3)
            readonly property int count: 28
            opacity: s.listening ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Repeater {
                model: wave.count
                Rectangle {
                    id: bar
                    required property int index
                    readonly property real u: index / (wave.count - 1)
                    /// Mais alta no meio, como uma voz.
                    readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.08 + 0.84 * u)), 1.4)
                    // Ondas largas (vizinhas parecidas) e uma fina, para
                    // textura: lê como voz, não como ruído.
                    readonly property real speech: {
                        const tt = s.shownTime
                        const a = Math.sin(tt * 6.2 - index * 0.34)
                        const b = Math.sin(tt * 2.7 + index * 0.21)
                        const c = Math.sin(tt * 11.3 - index * 0.62)
                        return 0.55 + 0.26 * a + 0.15 * b + 0.06 * c
                    }
                    readonly property real exact: s.listening ? 3 + s.shownLevel * 30 * envelope * speech : 3

                    width: s.px(3)
                    radius: width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    height: s.live && s.listening ? exact * s.unit : s.even(exact)
                    color: s.waveColor(u)
                    opacity: 0.95
                    Behavior on height {
                        enabled: !s.live || !s.listening
                        NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic }
                    }
                }
            }
        }

        Text {
            id: caption
            anchors.verticalCenter: parent.verticalCenter
            x: s.listening ? wave.x + wave.width + s.px(14) : wave.x
            width: parent.width - x - s.px(22)
            Behavior on x { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
            text: s.label
            color: s.error ? (s.dark ? "#ffb9c4" : Tokens.inkError(false)) : (s.dark ? "#f4f1ff" : Tokens.ink(false))
            font.pixelSize: s.px(13)
            font.weight: Font.DemiBold
            // Algarismos de largura igual: o tempo não treme a cada décimo.
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
