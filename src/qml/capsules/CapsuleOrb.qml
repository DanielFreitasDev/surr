import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * Orbe: uma esfera de luz que respira com a voz. A esfera (52 px) é feita de
 * camadas de gradiente radial — núcleo quase branco, a cor, a luz de borda e
 * um reflexo especular no alto à esquerda —, com um redemoinho interno (dois
 * gradientes cônicos que giram em sentidos opostos) e um halo que cresce e
 * acende com o nível do microfone. Gravando, três partículas orbitam numa
 * elipse inclinada, passando por trás e pela frente da esfera, e uma fita de
 * voz corre na pílula ao lado do tempo.
 *
 * A legenda mora numa pílula à direita; a esfera sobrepõe a ponta dela. Fora
 * da gravação a esfera toma a cor do estado: trabalhando, o redemoinho
 * acelera; pronto, verde com um visto; erro, vermelho com "!" e um tremor
 * curto; aviso, âmbar com "i".
 *
 * Escura: a de sempre, com a sombra da pílula em duas camadas tingidas
 * (CapsuleTokens.js). Clara: a esfera numa pílula quase branca. Luz difusa
 * sobre o branco vira mancha, então o halo dá lugar a uma sombra colorida
 * curta, embaixo da esfera (a luz vem de cima), que acende com a voz como o
 * halo acendia; a esfera perde a luz de borda (um contorno claro sumiria no
 * branco) e se aprofunda na borda, para a silhueta ler sobre a pílula e sobre
 * o papel de parede. As partículas e a fita viram cor sólida. A cor chega
 * adaptada ao tema (≥ 3,2:1 sobre o corpo).
 *
 * Grade de pixels: toda medida passa por px(); a esfera e a pílula têm altura
 * par e o mesmo meio, arredondado; o que anima a cada quadro (órbita, fita,
 * halo) fica contínuo. Tudo é forma e gradiente (QtQuick.Shapes) e os
 * símbolos são traços, não fonte: aparece igual no renderizador por
 * software, sem MultiEffect.
 */
CapsuleStyle {
    id: s

    designWidth: 300
    designHeight: 76

    // ---- Paleta -----------------------------------------------------------
    /// Fora da gravação, a esfera toma a cor do estado. Gravando, `tone` já é
    /// a cor da cápsula; a transição entre as duas é suave. As duas chegam
    /// adaptadas ao tema.
    property color c: s.working || s.success || s.error || s.notice ? s.tone : s.accent
    Behavior on c { ColorAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    readonly property color cLight: Styles.mix(s.c, "#ffffff", s.dark ? 0.42 : 0.3)
    readonly property color cCore: Styles.mix(s.c, "#ffffff", 0.82)
    readonly property color cDeep: Styles.mix(s.c, "#0b0618", 0.58)
    /// Claro: a borda da esfera escurece um pouco (tinta violeta da marca, não
    /// preto), em vez de acender; é o que desenha a silhueta sobre o branco.
    readonly property color cRim: Styles.mix(s.c, "#1b1640", 0.28)
    /// Os braços escuros do redemoinho.
    readonly property color swirlDeep: s.dark ? s.cDeep : s.cRim
    readonly property bool marked: s.success || s.error || s.notice

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: a esfera não pisca entre sílabas.
    property real lv: 0
    /// Ângulo do redemoinho, integrado quadro a quadro: a velocidade muda com
    /// a fase e com a voz, e mudar a duração de uma animação em curso só
    /// valeria na volta seguinte.
    property real spin: 35
    FrameAnimation {
        running: s.animating
        onTriggered: {
            s.t += frameTime
            const target = s.recording ? s.level : (s.preparing ? 0.1 : 0)
            const k = target > s.lv ? 0.3 : 0.07
            s.lv += (target - s.lv) * k
            const speed = s.working ? 420 : (s.preparing ? 170 : (s.recording ? 60 + 280 * s.lv : 35))
            s.spin = (s.spin + frameTime * speed) % 360
        }
    }
    // Parada (miniatura da galeria): um instante bonito e fixo.
    readonly property real shownLevel: s.live ? lv : (s.listening ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.3
    readonly property real shownSpin: s.live ? spin : 35

    /// Brilho de base do halo por fase; o nível da voz soma por cima.
    property real stateGlow: s.listening ? 0.22 : (s.working ? 0.5 : (s.marked ? 0.75 : 0))
    Behavior on stateGlow { NumberAnimation { duration: s.motion.morph; easing.type: Easing.OutCubic } }
    readonly property real glow: Math.min(1, s.stateGlow + 0.85 * s.shownLevel
                                          + (s.working ? 0.12 * Math.sin(s.shownTime * 5) : 0))

    // ---- Geometria ---------------------------------------------------------
    // A esfera e a pílula têm altura par e o mesmo topo arredondado para
    // baixo: os dois meios coincidem e caem na grade em qualquer tamanho
    // (a cápsula Pequena tem 65 px de altura, e height / 2 cairia em 32,5).
    readonly property int sphereSize: s.even(52)
    readonly property int cx: s.px(12) + sphereSize / 2
    readonly property int cy: Math.floor((s.height - sphereSize) / 2) + sphereSize / 2

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }
        transform: Translate { id: shake }

        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -5 * s.unit; duration: 50 }
            NumberAnimation { target: shake; property: "x"; to: 4 * s.unit; duration: 65 }
            NumberAnimation { target: shake; property: "x"; to: -2.5 * s.unit; duration: 65 }
            NumberAnimation { target: shake; property: "x"; to: 1 * s.unit; duration: 60 }
            NumberAnimation { target: shake; property: "x"; to: 0; duration: 70 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // ---- Pílula da legenda ---------------------------------------------
        // Sai de trás da esfera na entrada. Sombra em duas camadas, como a
        // Clássica: a ambiente vem de uma pílula igual por baixo (a de cima
        // cobre o miolo), e só existe com GPU. A borda já vem misturada com o
        // corpo: o ShadowedRectangle pinta a borda sobre a sombra, e uma borda
        // translúcida deixaria o papel de parede claro vazar num anel.
        Item {
            id: pill
            property real shift: s.shown ? 0 : -34 * s.unit
            Behavior on shift { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
            x: s.cx + shift
            y: s.cy - height / 2
            width: s.width - s.cx
            height: s.even(40)
            readonly property real radius: height / 2
            /// Escura: o vidro escuro de sempre (93 %); clara: o corpo dos tokens.
            readonly property color fill: s.dark ? Qt.rgba(0.075, 0.063, 0.118, 0.93) : Tokens.body(false)
            opacity: s.shown ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

            Kirigami.ShadowedRectangle {
                anchors.fill: parent
                radius: pill.radius
                color: pill.fill
                shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
                shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
                shadow.color: Tokens.shadowColor(s.dark, "ambient")
            }
            Kirigami.ShadowedRectangle {
                anchors.fill: parent
                radius: pill.radius
                color: pill.fill
                border.color: s.dark ? Qt.rgba(0.17, 0.155, 0.235, 0.93) : Tokens.edge(false)
                border.width: 1
                shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
                shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
                shadow.color: Tokens.shadowColor(s.dark, "contact")
            }

            // Reflexo de cima: a pílula escura é vidro, não um recorte chapado.
            // A forma é a pílula inteira (1 px para dentro) e quem para na
            // metade é o gradiente: um retângulo de meia altura teria o raio
            // do canto limitado à metade da altura e vazaria da curva. No
            // claro a sombra já diz "isto está acima".
            Shape {
                anchors.fill: parent
                visible: s.dark
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: 0
                        y2: pill.height * 0.5
                        GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.07) }
                        GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                    }
                    PathRectangle { x: 1; y: 1; width: pill.width - 2; height: pill.height - 2; radius: (pill.height - 2) / 2 }
                }
            }
        }

        // ---- Halo (escura) ----------------------------------------------------
        // Por cima da pílula: a luz da esfera tinge a ponta dela, como luz de
        // verdade. O gradiente é desenhado num quadrado e zera exatamente no
        // círculo inscrito; a escala achata e cresce com a voz. No máximo o
        // raio vertical é 60 px a partir do centro (38 da cápsula + 22 da
        // folga), então se apaga antes da borda da janela.
        Shape {
            id: halo
            readonly property real d: 120 * s.unit
            x: s.cx - d / 2
            y: s.cy - d / 2
            width: d
            height: d
            visible: s.dark
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.35 + 0.65 * s.glow
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: halo.d / 2
                    centerY: halo.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: halo.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0.8) }
                    GradientStop { position: 0.45; color: Qt.alpha(s.c, 0.62) }
                    GradientStop { position: 0.66; color: Qt.alpha(s.c, 0.26) }
                    GradientStop { position: 0.84; color: Qt.alpha(s.c, 0.07) }
                    GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                }
                PathRectangle { width: halo.d; height: halo.d }
            }
            transform: Scale {
                origin.x: halo.d / 2
                origin.y: halo.d / 2
                readonly property real k: 0.62 + 0.38 * s.glow
                xScale: k * 1.12
                yScale: k
            }
        }

        // ---- Sombra colorida (clara) ----------------------------------------
        // A esfera ilumina o que está embaixo dela: uma elipse achatada da
        // cor, centrada no pé da esfera: a metade de cima fica escondida
        // atrás dela e só a de baixo aparece (luz de cima). Acende e alarga
        // com a voz, no lugar do halo. O ponto mais baixo fica 34 px abaixo
        // do meio (72 de 76): dentro da própria cápsula.
        Shape {
            id: glowShadow
            readonly property real d: s.sphereSize
            x: s.cx - d / 2
            y: s.cy + d * 0.5 - d / 2
            width: d
            height: d
            visible: !s.dark
            preferredRendererType: Shape.CurveRenderer
            opacity: 0.5 + 0.5 * s.glow
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: glowShadow.d / 2
                    centerY: glowShadow.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: glowShadow.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0.62) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.c, 0.26) }
                    GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                }
                PathRectangle { width: glowShadow.d; height: glowShadow.d }
            }
            transform: Scale {
                origin.x: glowShadow.d / 2
                origin.y: glowShadow.d / 2
                xScale: 0.9 + 0.25 * s.glow
                yScale: 0.3
            }
        }

        // ---- Partículas -----------------------------------------------------
        // Órbita elíptica inclinada: na metade de baixo da elipse a partícula
        // passa na frente da esfera (z acima), na de cima, por trás e mais
        // apagada. Dá profundidade sem 3D nenhum. No claro, uma pérola: borda
        // na cor (o miolo branco sumiria no branco) e centro claro (um ponto
        // só da cor, na frente da esfera, parecia uma mancha nela).
        Repeater {
            model: 3
            Shape {
                id: mote
                required property int index
                readonly property real a: s.shownTime * (1.3 + 1.6 * s.shownLevel) + index * 2.094 + index * index * 0.3
                readonly property real rx: (37 + index * 3) * s.unit
                readonly property real ry: (10 + index * 2) * s.unit
                readonly property real tilt: -0.32
                readonly property real ox: Math.cos(a) * rx
                readonly property real oy: Math.sin(a) * ry
                readonly property bool front: Math.sin(a) > 0
                readonly property real d: 15 * s.unit
                x: s.cx + ox * Math.cos(tilt) - oy * Math.sin(tilt) - d / 2
                y: s.cy + ox * Math.sin(tilt) + oy * Math.cos(tilt) - d / 2
                z: front ? 3 : 1
                width: d
                height: d
                scale: front ? 1 : 0.7
                opacity: s.recording ? (front ? 1 : 0.45) : 0
                Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                visible: opacity > 0
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: mote.d / 2
                        centerY: mote.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: mote.d / 2
                        GradientStop { position: 0; color: s.dark ? "#ffffff" : Styles.mix(s.c, "#ffffff", 0.6) }
                        GradientStop { position: 0.22; color: s.dark ? Qt.alpha(s.cCore, 0.95) : s.c }
                        // No escuro esta parada coincide com a seguinte: o
                        // gradiente de sempre, sem mudar.
                        GradientStop { position: s.dark ? 0.45 : 0.34; color: s.dark ? Qt.alpha(s.cLight, 0.35) : Qt.alpha(s.c, 0.5) }
                        GradientStop { position: 0.45; color: s.dark ? Qt.alpha(s.cLight, 0.35) : Qt.alpha(s.c, 0.08) }
                        GradientStop { position: 1; color: Qt.alpha(s.dark ? s.cLight : s.c, 0) }
                    }
                    PathRectangle { width: mote.d; height: mote.d; radius: mote.d / 2 }
                }
            }
        }

        // ---- A esfera -------------------------------------------------------
        Item {
            id: sphere
            readonly property real d: s.sphereSize
            x: s.cx - d / 2
            y: s.cy - d / 2
            z: 2
            width: d
            height: d

            /// Entrada: nasce pequena e estoura de leve (o "pop" da tabela).
            property real pop: s.shown ? 1 : 0.35
            Behavior on pop {
                NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
            }
            /// Preparando: respira devagar, à espera da primeira amostra.
            readonly property real breath: s.preparing ? 0.5 + 0.5 * Math.sin(s.shownTime * 4.2) : 0
            scale: pop * ((s.preparing ? 0.9 : 1) + 0.08 * s.shownLevel + 0.03 * breath)

            // Base: a cor com o foco deslocado para o alto à esquerda, de onde
            // vem a luz; embaixo à direita ela se aprofunda e dá o volume. No
            // claro o centro é menos branco (a esfera é a cor, não uma luz) e
            // a borda escurece até cRim, que lê sobre o branco.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        focalX: sphere.d * 0.4
                        focalY: sphere.d * 0.36
                        centerRadius: sphere.d / 2
                        GradientStop { position: 0; color: s.dark ? s.cCore : Styles.mix(s.c, "#ffffff", 0.62) }
                        GradientStop { position: 0.3; color: s.cLight }
                        GradientStop { position: 0.7; color: s.c }
                        GradientStop { position: 1; color: s.dark ? s.cDeep : s.cRim }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Redemoinho: dois cônicos em sentidos opostos (braços claros e
            // escuros). Um só pareceria uma pizza girando; dois cruzados
            // parecem fluido. O centro, onde os braços convergem, fica sob o
            // núcleo logo abaixo. No claro, mais leve e com braços na cor da
            // borda (não quase pretos): sobre o branco, o braço escuro pesava
            // e o ponto onde os braços convergem aparecia.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                opacity: (s.marked ? 0.25 : (s.working ? 0.95 : 0.6)) * (s.dark ? 1 : 0.7)
                Behavior on opacity { NumberAnimation { duration: s.motion.morph } }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: ConicalGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        angle: s.shownSpin
                        GradientStop { position: 0; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 0.12; color: Qt.alpha(s.cCore, 0.4) }
                        GradientStop { position: 0.3; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 0.62; color: Qt.alpha(s.cCore, 0.32) }
                        GradientStop { position: 0.8; color: Qt.alpha(s.cCore, 0) }
                        GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: ConicalGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        angle: 140 - s.shownSpin * 0.62
                        GradientStop { position: 0; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 0.2; color: Qt.alpha(s.swirlDeep, 0.38) }
                        GradientStop { position: 0.36; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 0.55; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 0.72; color: Qt.alpha(s.swirlDeep, 0.3) }
                        GradientStop { position: 0.88; color: Qt.alpha(s.swirlDeep, 0) }
                        GradientStop { position: 1; color: Qt.alpha(s.swirlDeep, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Núcleo: luz quase branca no meio, que esconde a convergência
            // dos cônicos e acende com a voz. No claro, mais contido: um miolo
            // branco forte deixaria a esfera lavada sobre a pílula branca.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                opacity: (s.recording ? 0.55 + 0.45 * s.shownLevel : 0.9) * (s.dark ? 1 : 0.85)
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d * 0.47
                        focalX: centerX
                        focalY: centerY
                        centerRadius: sphere.d * 0.4
                        GradientStop { position: 0; color: Qt.alpha(s.cCore, 0.9) }
                        GradientStop { position: 0.45; color: Qt.alpha(s.cCore, 0.3) }
                        GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Luz de borda (fresnel), só no escuro: a esfera acende no
            // contorno, o que a separa do papel de parede escuro e da pílula.
            // No claro um contorno claro apagaria a silhueta.
            Shape {
                anchors.fill: parent
                visible: s.dark
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: sphere.d / 2
                        centerY: sphere.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: sphere.d / 2
                        GradientStop { position: 0; color: Qt.alpha(s.cLight, 0) }
                        GradientStop { position: 0.76; color: Qt.alpha(s.cLight, 0) }
                        GradientStop { position: 0.93; color: Qt.alpha(s.cLight, 0.42) }
                        GradientStop { position: 1; color: Qt.alpha(s.cCore, 0.6) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Reflexo especular no alto à esquerda: elipse inclinada (o
            // círculo achatado, pela mesma razão do halo). Nos dois temas: é
            // a luz de cima batendo na esfera.
            Shape {
                id: spec
                readonly property real d: 18 * s.unit
                x: sphere.d * 0.33 - d / 2
                y: sphere.d * 0.27 - d / 2
                width: d
                height: d
                rotation: -38
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: spec.d / 2
                        centerY: spec.d / 2
                        focalX: centerX
                        focalY: centerY
                        centerRadius: spec.d / 2
                        GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.92) }
                        GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.5) }
                        GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                    }
                    PathRectangle { width: spec.d; height: spec.d; radius: spec.d / 2 }
                }
                transform: Scale {
                    origin.x: spec.d / 2
                    origin.y: spec.d / 2
                    xScale: 1.3
                    yScale: 0.66
                }
            }

            // Preparando: um arco fino gira em volta, à espera do microfone
            // ("preparando" não pode parecer "gravando"). O arco passa da
            // pílula para o papel de parede: no claro, a cor cheia.
            Shape {
                id: arc
                readonly property int d: s.even(66)
                anchors.centerIn: parent
                width: d
                height: d
                visible: s.preparing
                rotation: s.shownSpin * 1.4
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: s.dark ? Qt.alpha(s.cLight, 0.85) : s.c
                    strokeWidth: 1.8 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 2 * s.unit
                        radiusY: radiusX
                        startAngle: 0
                        sweepAngle: 110
                    }
                }
                ShapePath {
                    strokeColor: Qt.alpha(s.dark ? s.cLight : s.c, s.dark ? 0.35 : 0.45)
                    strokeWidth: 1.4 * s.unit
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arc.d / 2
                        centerY: arc.d / 2
                        radiusX: arc.d / 2 - 2 * s.unit
                        radiusY: radiusX
                        startAngle: 180
                        sweepAngle: 60
                    }
                }
            }

            // Símbolo do desfecho: traços, não fonte (nítidos em qualquer
            // tamanho e iguais em toda máquina), desenhados na grade de 52 e
            // escalados com a esfera, com um fio de 1 px embaixo (sombra ou
            // realce, conforme o tema) que dá o relevo.
            Item {
                id: mark
                anchors.fill: parent
                readonly property real k: sphere.d / 52
                opacity: s.marked ? 1 : 0
                scale: s.marked ? 1 : 0.4
                Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
                Behavior on scale {
                    NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutBack; easing.overshoot: Tokens.popOvershoot }
                }
                visible: opacity > 0

                function pt(x, y) {
                    return Qt.point(x * k, y * k)
                }

                Repeater {
                    model: 2
                    Shape {
                        id: glyph
                        required property int index
                        readonly property bool shade: index === 0
                        width: mark.width
                        height: mark.height
                        y: shade ? 1.2 * s.unit : 0
                        preferredRendererType: Shape.CurveRenderer
                        // O sinal na cor que lê sobre o tom (Tokens.onTone): na
                        // esfera escura (os tons do claro), branco em relevo com
                        // sombra escura embaixo; na esfera clara (os tons do
                        // escuro e o âmbar do aviso no claro) o branco não lê,
                        // então o sinal é escuro e entalhado, com o realce claro
                        // embaixo (a luz vem de cima nos dois).
                        readonly property color ink: shade ? (Tokens.signIsInk(s.dark, s.tone) ? Qt.alpha("#ffffff", 0.45) : Qt.alpha(s.cDeep, 0.7))
                                                           : Tokens.onTone(s.dark, s.tone)
                        // Visto.
                        ShapePath {
                            strokeColor: s.success ? glyph.ink : "transparent"
                            strokeWidth: 3.6 * s.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin
                            PathPolyline { path: [mark.pt(17, 27), mark.pt(23.5, 33), mark.pt(35.5, 19.5)] }
                        }
                        // "!" no erro, "i" no aviso: haste e ponto.
                        ShapePath {
                            strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                            strokeWidth: 3.6 * s.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            PathPolyline { path: s.notice ? [mark.pt(26, 24.5), mark.pt(26, 35)] : [mark.pt(26, 16), mark.pt(26, 28.5)] }
                        }
                        ShapePath {
                            strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                            strokeWidth: 4.4 * s.unit
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            PathPolyline { path: s.notice ? [mark.pt(26, 17.4), mark.pt(26, 17.5)] : [mark.pt(26, 35.4), mark.pt(26, 35.5)] }
                        }
                    }
                }
            }
        }

        // ---- Legenda ----------------------------------------------------------
        // Gravando, o tempo ocupa uma largura fixa e a fita de voz vem depois:
        // o começo da fita não pula quando o tempo passa de 9,9 para 10,0 s.
        Text {
            id: caption
            readonly property real textLeft: pill.x + s.px(44)
            x: textLeft
            // Arredondado: a altura do texto pode ser ímpar, e meio pixel
            // borraria as letras.
            y: Math.round(s.cy - height / 2)
            z: 4
            width: s.recording ? s.px(52) : pill.x + pill.width - textLeft - s.px(18)
            opacity: pill.opacity
            text: s.label
            // Escura: os tons de sempre; clara: os textos da janela (16,9:1
            // e 5,6:1 sobre o corpo).
            color: s.error ? (s.dark ? "#ffc4cd" : Tokens.inkError(false)) : (s.dark ? "#f4f1ff" : Tokens.ink(false))
            font.pixelSize: s.px(13)
            font.weight: Font.DemiBold
            // Algarismos de largura igual: o tempo não treme a cada décimo.
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }

        // Fita de voz: duas faixas espelhadas sobrepostas, que se apagam nas
        // pontas por um gradiente horizontal (nunca acabam num corte reto).
        // No claro, a faixa de fora é a cor cheia, aprofundando no fim, e a de
        // dentro um realce claro: o volume vem da cor, não do brilho.
        Shape {
            id: ribbon
            readonly property int n: 36
            x: caption.textLeft + s.px(56)
            y: s.cy - height / 2
            z: 4
            width: pill.x + pill.width - x - s.px(18)
            height: s.even(30)
            opacity: s.recording ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: s.motion.fade } }
            visible: opacity > 0
            preferredRendererType: Shape.CurveRenderer

            function band(phase, gain) {
                const top = []
                const bottom = []
                const mid = ribbon.height / 2
                const tt = s.shownTime
                for (let i = 0; i < ribbon.n; ++i) {
                    const u = i / (ribbon.n - 1)
                    // Mais alta no meio, como uma voz; três senos dão textura.
                    const env = Math.pow(Math.sin(Math.PI * u), 1.6)
                    const w = 0.55 + 0.25 * Math.sin(tt * 5.8 - u * 9 + phase)
                            + 0.14 * Math.sin(tt * 2.6 + u * 5.3 + phase * 2)
                            + 0.06 * Math.sin(tt * 10.7 - u * 17)
                    const a = (0.8 + env * gain * (1 + 15 * s.shownLevel * w)) * s.unit
                    const x = u * ribbon.width
                    top.push(Qt.point(x, mid - a))
                    bottom.unshift(Qt.point(x, mid + a))
                }
                return top.concat(bottom)
            }

            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: ribbon.width
                    y2: 0
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0) }
                    GradientStop { position: 0.25; color: Qt.alpha(s.c, s.dark ? 0.75 : 0.95) }
                    GradientStop { position: 0.75; color: s.dark ? Qt.alpha(s.cLight, 0.75) : Qt.alpha(s.cRim, 0.9) }
                    GradientStop { position: 1; color: Qt.alpha(s.dark ? s.cLight : s.cRim, 0) }
                }
                PathPolyline { path: ribbon.band(0, 1) }
            }
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: ribbon.width
                    y2: 0
                    GradientStop { position: 0; color: Qt.alpha(s.cCore, 0) }
                    GradientStop { position: 0.4; color: Qt.alpha(s.cCore, s.dark ? 0.55 : 0.6) }
                    GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                }
                PathPolyline { path: ribbon.band(2.1, 0.55) }
            }
        }
    }
}
