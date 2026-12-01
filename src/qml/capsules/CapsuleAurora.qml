import QtQuick
import QtQuick.Shapes
import "Styles.js" as Styles

/*
 * Aurora: a cara do surr. Vidro escuro, borda em gradiente que gira devagar,
 * brilho que respira com a voz e 28 barras numa onda que corre, nas cores da
 * marca (coral → orquídea → turquesa).
 *
 * Com outra cor escolhida, o gradiente nasce dela (mais clara → ela → vizinha
 * no círculo de cores), para a escolha do usuário mandar no visual inteiro.
 *
 * Tudo é forma e gradiente (QtQuick.Shapes): aparece igual no renderizador
 * por software, sem MultiEffect.
 */
CapsuleStyle {
    id: s

    implicitWidth: 344
    implicitHeight: 60

    // ---- Paleta -----------------------------------------------------------
    readonly property bool brand: Qt.colorEqual(s.accent, Styles.find("aurora").accent)
    readonly property color c1: brand ? "#ff7a8a" : Qt.lighter(s.accent, 1.45)
    readonly property color c2: s.accent
    readonly property color c3: brand ? "#2fd6c6" : Qt.hsla((s.accent.hslHue + 0.12) % 1, Math.min(1, s.accent.hslSaturation + 0.1), Math.min(0.72, s.accent.hslLightness + 0.06), 1)
    /// Fora da gravação, o anel e o orbe tomam a cor do estado.
    readonly property bool byTone: s.working || s.success || s.error || s.notice
    readonly property color ringA: byTone ? Qt.lighter(s.tone, 1.3) : c1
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
            y: s.shown ? 0 : 6
            Behavior on y { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 320; easing.type: Easing.OutBack; easing.overshoot: 1.6 } }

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

        // Aura: brilho difuso por baixo, que respira com a voz. O gradiente
        // é desenhado num círculo (zera exatamente na borda dele) e o círculo
        // é achatado na elipse: numa forma achatada o gradiente circular
        // acabaria antes de se apagar, e a borda da forma apareceria reta.
        Shape {
            id: aura
            readonly property real d: 200
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.6 + s.shownLevel * 0.4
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
                xScale: (body.width + 90) / aura.d
                yScale: (body.height + 44) / aura.d
            }
        }

        // Sombra curta, para descolar do papel de parede claro.
        Shape {
            anchors.fill: parent
            anchors.topMargin: 5
            anchors.bottomMargin: -9
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height + 4
                    GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0) }
                    GradientStop { position: 0.8; color: Qt.rgba(0, 0, 0, 0.32) }
                    GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0) }
                }
                PathRectangle { width: body.width - 20; height: body.height + 4; radius: (body.height + 4) / 2 }
            }
        }

        // Vidro escuro.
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
                    GradientStop { position: 0; color: Qt.rgba(0.11, 0.09, 0.18, 0.94) }
                    GradientStop { position: 1; color: Qt.rgba(0.05, 0.05, 0.10, 0.95) }
                }
                PathRectangle { width: glass.width; height: glass.height; radius: glass.height / 2 }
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
                    y2: body.height * 0.55
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.07) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { x: 1.5; y: 1.5; width: body.width - 3; height: body.height * 0.55; topLeftRadius: (body.height - 3) / 2; topRightRadius: (body.height - 3) / 2 }
            }
        }

        // Borda em gradiente que gira: o anel é a diferença entre dois
        // retângulos arredondados (regra par-ímpar).
        Shape {
            id: ring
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
                PathRectangle { x: 1.6; y: 1.6; width: ring.width - 3.2; height: ring.height - 3.2; radius: (ring.height - 3.2) / 2 }
            }
        }

        // ---- Conteúdo -----------------------------------------------------
        // Orbe à esquerda: o estado em uma bolinha.
        Item {
            id: orb
            x: 18
            anchors.verticalCenter: parent.verticalCenter
            width: 24
            height: 24

            Shape {
                anchors.centerIn: parent
                width: 44
                height: 44
                preferredRendererType: Shape.CurveRenderer
                opacity: s.listening ? 0.5 + s.shownLevel * 0.5 : 0.45
                scale: s.listening ? 0.85 + s.shownLevel * 0.35 : 0.8
                Behavior on scale { NumberAnimation { duration: 120 } }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: 22
                        centerY: 22
                        focalX: 22
                        focalY: 22
                        centerRadius: 22
                        GradientStop { position: 0; color: Qt.alpha(s.ringB, 0.55) }
                        GradientStop { position: 1; color: Qt.alpha(s.ringB, 0) }
                    }
                    PathRectangle { width: 44; height: 44; radius: 22 }
                }
            }
            // Núcleo: forma, não Rectangle com gradiente (que o renderizador
            // por software desenha octogonal nesse tamanho).
            Shape {
                anchors.centerIn: parent
                width: 14
                height: 14
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: 5
                        centerY: 4.5
                        focalX: 5
                        focalY: 4.5
                        centerRadius: 11
                        GradientStop { position: 0; color: Qt.lighter(s.ringB, 1.45) }
                        GradientStop { position: 1; color: s.ringB }
                    }
                    PathRectangle { width: 14; height: 14; radius: 7 }
                }
                Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutBack } }
                scale: s.success || s.error || s.notice ? 1.45 : 1
                Text {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -0.5
                    visible: s.success || s.error || s.notice
                    text: s.success ? "✓" : (s.error ? "!" : "i")
                    color: "#ffffff"
                    font.pixelSize: 9
                    font.bold: true
                }
            }
            // Preparando: um arco gira em volta do orbe.
            Shape {
                anchors.centerIn: parent
                width: 24
                height: 24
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
                    strokeWidth: 1.8
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: 12
                        centerY: 12
                        radiusX: 10.5
                        radiusY: 10.5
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
            x: 54
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3
            readonly property int count: 28
            opacity: s.listening ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 200 } }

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

                    width: 3
                    radius: 1.5
                    anchors.verticalCenter: parent.verticalCenter
                    height: s.listening ? 3 + s.shownLevel * 30 * envelope * speech : 3
                    color: s.waveColor(u)
                    opacity: 0.95
                    Behavior on height {
                        enabled: !s.live || !s.listening
                        NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                    }
                }
            }
        }

        Text {
            id: caption
            anchors.verticalCenter: parent.verticalCenter
            x: s.listening ? wave.x + wave.width + 14 : wave.x
            width: parent.width - x - 22
            Behavior on x { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            text: s.label
            color: s.error ? "#ffb9c4" : "#f4f1ff"
            font.pixelSize: 13
            font.weight: Font.DemiBold
            // Algarismos de largura igual: o tempo não treme a cada décimo.
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
