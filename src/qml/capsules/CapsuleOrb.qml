import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles

/*
 * Orbe: uma esfera de luz que respira com a voz. A esfera (52 px) é feita de
 * camadas de gradiente radial — núcleo quase branco, a cor, a luz de borda e
 * um reflexo especular no alto à esquerda —, com um redemoinho interno (dois
 * gradientes cônicos que giram em sentidos opostos) e um halo que cresce e
 * acende com o nível do microfone. Gravando, três partículas orbitam numa
 * elipse inclinada, passando por trás e pela frente da esfera, e uma fita de
 * voz corre na pílula ao lado do tempo.
 *
 * A legenda mora numa pílula escura translúcida à direita; a esfera sobrepõe
 * a ponta dela. Fora da gravação a esfera toma a cor do estado: trabalhando,
 * o redemoinho acelera; pronto, verde com um visto; erro, vermelho com "!" e
 * um tremor curto; aviso, âmbar com "i".
 *
 * Tudo é forma e gradiente (QtQuick.Shapes) e os símbolos são traços, não
 * fonte: aparece igual no renderizador por software, sem MultiEffect.
 */
CapsuleStyle {
    id: s

    implicitWidth: 300
    implicitHeight: 76

    // ---- Paleta -----------------------------------------------------------
    /// Fora da gravação, a esfera toma a cor do estado. Gravando, `tone` já é
    /// a cor da cápsula; a transição entre as duas é suave.
    property color c: s.working || s.success || s.error || s.notice ? s.tone : s.accent
    Behavior on c { ColorAnimation { duration: 320; easing.type: Easing.OutCubic } }
    readonly property color cLight: Styles.mix(s.c, "#ffffff", 0.42)
    readonly property color cCore: Styles.mix(s.c, "#ffffff", 0.82)
    readonly property color cDeep: Styles.mix(s.c, "#0b0618", 0.58)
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
    Behavior on stateGlow { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    readonly property real glow: Math.min(1, s.stateGlow + 0.85 * s.shownLevel
                                          + (s.working ? 0.12 * Math.sin(s.shownTime * 5) : 0))

    // ---- Geometria ---------------------------------------------------------
    readonly property real sphereSize: 52
    readonly property real cx: 12 + sphereSize / 2
    readonly property real cy: height / 2

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        transform: Translate { id: shake }

        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: shake; property: "x"; to: -5; duration: 50 }
            NumberAnimation { target: shake; property: "x"; to: 4; duration: 65 }
            NumberAnimation { target: shake; property: "x"; to: -2.5; duration: 65 }
            NumberAnimation { target: shake; property: "x"; to: 1; duration: 60 }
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
        // Sai de trás da esfera na entrada. A borda já vem misturada com o
        // corpo: o ShadowedRectangle pinta a borda sobre a sombra, e uma
        // borda translúcida deixaria o papel de parede claro vazar num anel.
        Kirigami.ShadowedRectangle {
            id: pill
            property real shift: s.shown ? 0 : -34
            Behavior on shift { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
            x: s.cx + shift
            y: (s.height - height) / 2
            width: s.width - s.cx
            height: 40
            radius: height / 2
            color: Qt.rgba(0.075, 0.063, 0.118, 0.93)
            border.color: Qt.rgba(0.17, 0.155, 0.235, 0.93)
            border.width: 1
            shadow.size: 12
            shadow.yOffset: 3
            shadow.color: Qt.rgba(0, 0, 0, 0.38)
            opacity: s.shown ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

            // Reflexo de cima: a pílula é vidro escuro, não um recorte chapado.
            Shape {
                anchors.fill: parent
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
                    PathRectangle { x: 1; y: 1; width: pill.width - 2; height: pill.height * 0.5; topLeftRadius: pill.radius - 1; topRightRadius: pill.radius - 1 }
                }
            }
        }

        // ---- Halo -----------------------------------------------------------
        // Por cima da pílula: a luz da esfera tinge a ponta dela, como luz de
        // verdade. O gradiente é desenhado num quadrado e zera exatamente no
        // círculo inscrito; a escala achata e cresce com a voz. No máximo o
        // raio vertical é 60 px a partir do centro (38 da cápsula + 22 da
        // folga), então se apaga antes da borda da janela.
        Shape {
            id: halo
            readonly property real d: 120
            x: s.cx - d / 2
            y: s.cy - d / 2
            width: d
            height: d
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

        // ---- Partículas -----------------------------------------------------
        // Órbita elíptica inclinada: na metade de baixo da elipse a partícula
        // passa na frente da esfera (z acima), na de cima, por trás e mais
        // apagada. Dá profundidade sem 3D nenhum.
        Repeater {
            model: 3
            Shape {
                id: mote
                required property int index
                readonly property real a: s.shownTime * (1.3 + 1.6 * s.shownLevel) + index * 2.094 + index * index * 0.3
                readonly property real rx: 37 + index * 3
                readonly property real ry: 10 + index * 2
                readonly property real tilt: -0.32
                readonly property real px: Math.cos(a) * rx
                readonly property real py: Math.sin(a) * ry
                readonly property bool front: Math.sin(a) > 0
                readonly property real d: 15
                x: s.cx + px * Math.cos(tilt) - py * Math.sin(tilt) - d / 2
                y: s.cy + px * Math.sin(tilt) + py * Math.cos(tilt) - d / 2
                z: front ? 3 : 1
                width: d
                height: d
                scale: front ? 1 : 0.7
                opacity: s.recording ? (front ? 1 : 0.45) : 0
                Behavior on opacity { NumberAnimation { duration: 220 } }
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
                        GradientStop { position: 0; color: "#ffffff" }
                        GradientStop { position: 0.22; color: Qt.alpha(s.cCore, 0.95) }
                        GradientStop { position: 0.45; color: Qt.alpha(s.cLight, 0.35) }
                        GradientStop { position: 1; color: Qt.alpha(s.cLight, 0) }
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

            /// Entrada: nasce pequena e estoura de leve (OutBack).
            property real pop: s.shown ? 1 : 0.35
            Behavior on pop { NumberAnimation { duration: 280; easing.type: Easing.OutBack; easing.overshoot: 2.2 } }
            /// Preparando: respira devagar, à espera da primeira amostra.
            readonly property real breath: s.preparing ? 0.5 + 0.5 * Math.sin(s.shownTime * 4.2) : 0
            scale: pop * ((s.preparing ? 0.9 : 1) + 0.08 * s.shownLevel + 0.03 * breath)

            // Base: a cor com o foco deslocado para o alto à esquerda, de onde
            // vem a luz; embaixo à direita ela se aprofunda e dá o volume.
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
                        GradientStop { position: 0; color: s.cCore }
                        GradientStop { position: 0.3; color: s.cLight }
                        GradientStop { position: 0.7; color: s.c }
                        GradientStop { position: 1; color: s.cDeep }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Redemoinho: dois cônicos em sentidos opostos (braços claros e
            // escuros). Um só pareceria uma pizza girando; dois cruzados
            // parecem fluido. O centro, onde os braços convergem, fica sob o
            // núcleo logo abaixo.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                opacity: s.marked ? 0.25 : (s.working ? 0.95 : 0.6)
                Behavior on opacity { NumberAnimation { duration: 300 } }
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
                        GradientStop { position: 0; color: Qt.alpha(s.cDeep, 0) }
                        GradientStop { position: 0.2; color: Qt.alpha(s.cDeep, 0.38) }
                        GradientStop { position: 0.36; color: Qt.alpha(s.cDeep, 0) }
                        GradientStop { position: 0.55; color: Qt.alpha(s.cDeep, 0) }
                        GradientStop { position: 0.72; color: Qt.alpha(s.cDeep, 0.3) }
                        GradientStop { position: 0.88; color: Qt.alpha(s.cDeep, 0) }
                        GradientStop { position: 1; color: Qt.alpha(s.cDeep, 0) }
                    }
                    PathRectangle { width: sphere.d; height: sphere.d; radius: sphere.d / 2 }
                }
            }

            // Núcleo: luz quase branca no meio, que esconde a convergência
            // dos cônicos e acende com a voz.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                opacity: s.recording ? 0.55 + 0.45 * s.shownLevel : 0.9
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

            // Luz de borda (fresnel): a esfera acende no contorno, o que a
            // separa tanto do papel de parede escuro quanto da pílula.
            Shape {
                anchors.fill: parent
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
            // círculo achatado, pela mesma razão do halo).
            Shape {
                id: spec
                readonly property real d: 18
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
            // ("preparando" não pode parecer "gravando").
            Shape {
                anchors.centerIn: parent
                width: 66
                height: 66
                visible: s.preparing
                rotation: s.shownSpin * 1.4
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: Qt.alpha(s.cLight, 0.85)
                    strokeWidth: 1.8
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc { centerX: 33; centerY: 33; radiusX: 31; radiusY: 31; startAngle: 0; sweepAngle: 110 }
                }
                ShapePath {
                    strokeColor: Qt.alpha(s.cLight, 0.35)
                    strokeWidth: 1.4
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc { centerX: 33; centerY: 33; radiusX: 31; radiusY: 31; startAngle: 180; sweepAngle: 60 }
                }
            }

            // Símbolo do desfecho: traços, não fonte (nítidos em qualquer
            // tamanho e iguais em toda máquina). Cada um tem uma sombra
            // escura de 1 px para ler sobre o núcleo claro.
            Item {
                id: mark
                anchors.fill: parent
                opacity: s.marked ? 1 : 0
                scale: s.marked ? 1 : 0.4
                Behavior on opacity { NumberAnimation { duration: 180 } }
                Behavior on scale { NumberAnimation { duration: 300; easing.type: Easing.OutBack; easing.overshoot: 2.4 } }
                visible: opacity > 0

                Repeater {
                    model: 2
                    Shape {
                        id: glyph
                        required property int index
                        readonly property bool shade: index === 0
                        width: mark.width
                        height: mark.height
                        y: shade ? 1.2 : 0
                        preferredRendererType: Shape.CurveRenderer
                        readonly property color ink: shade ? Qt.alpha(s.cDeep, 0.7) : "#ffffff"
                        // Visto.
                        ShapePath {
                            strokeColor: s.success ? glyph.ink : "transparent"
                            strokeWidth: 3.6
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin
                            PathPolyline { path: [Qt.point(17, 27), Qt.point(23.5, 33), Qt.point(35.5, 19.5)] }
                        }
                        // "!" no erro, "i" no aviso: haste e ponto.
                        ShapePath {
                            strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                            strokeWidth: 3.6
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            PathPolyline { path: s.notice ? [Qt.point(26, 24.5), Qt.point(26, 35)] : [Qt.point(26, 16), Qt.point(26, 28.5)] }
                        }
                        ShapePath {
                            strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                            strokeWidth: 4.4
                            fillColor: "transparent"
                            capStyle: ShapePath.RoundCap
                            PathPolyline { path: s.notice ? [Qt.point(26, 17.4), Qt.point(26, 17.5)] : [Qt.point(26, 35.4), Qt.point(26, 35.5)] }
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
            readonly property real textLeft: pill.x + 44
            x: textLeft
            anchors.verticalCenter: parent.verticalCenter
            z: 4
            width: s.recording ? 52 : pill.x + pill.width - textLeft - 18
            opacity: pill.opacity
            text: s.label
            color: s.error ? "#ffc4cd" : "#f4f1ff"
            font.pixelSize: 13
            font.weight: Font.DemiBold
            // Algarismos de largura igual: o tempo não treme a cada décimo.
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }

        // Fita de voz: duas faixas espelhadas sobrepostas, que se apagam nas
        // pontas por um gradiente horizontal (nunca acabam num corte reto).
        Shape {
            id: ribbon
            readonly property int n: 36
            x: caption.textLeft + 56
            anchors.verticalCenter: parent.verticalCenter
            z: 4
            width: pill.x + pill.width - x - 18
            height: 30
            opacity: s.recording ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 200 } }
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
                    const a = 0.8 + env * gain * (1 + 15 * s.shownLevel * w)
                    const px = u * ribbon.width
                    top.push(Qt.point(px, mid - a))
                    bottom.unshift(Qt.point(px, mid + a))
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
                    GradientStop { position: 0.25; color: Qt.alpha(s.c, 0.75) }
                    GradientStop { position: 0.75; color: Qt.alpha(s.cLight, 0.75) }
                    GradientStop { position: 1; color: Qt.alpha(s.cLight, 0) }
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
                    GradientStop { position: 0.4; color: Qt.alpha(s.cCore, 0.55) }
                    GradientStop { position: 1; color: Qt.alpha(s.cCore, 0) }
                }
                PathPolyline { path: ribbon.band(2.1, 0.55) }
            }
        }
    }
}
