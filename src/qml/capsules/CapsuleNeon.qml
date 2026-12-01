import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles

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
 * com uma cintilação curta.
 */
CapsuleStyle {
    id: s

    implicitWidth: 360
    implicitHeight: 58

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
    readonly property bool byTone: s.working || s.success || s.error || s.notice
    readonly property color c: neonize(byTone ? s.tone : s.accent)
    readonly property color cCore: Styles.mix(s.c, "#ffffff", 0.8)
    readonly property color cText: Styles.mix(s.c, "#ffffff", 0.62)

    // ---- Energia do tubo (a cintilação de letreiro) -----------------------
    /// 0 = tubo apagado (só o vidro), 1 = aceso. A cor troca de uma vez; a
    /// cintilação por cima esconde o salto, como num letreiro de verdade.
    property real power: 1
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
                s.run = (s.run + frameTime * 440) % tube.perimeter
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
        Behavior on opacity { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

        // Placa preta. A borda já vem misturada com o corpo (opaca): o
        // ShadowedRectangle pinta a borda sobre a sombra, e uma borda
        // translúcida deixaria o papel de parede claro vazar num anel.
        Kirigami.ShadowedRectangle {
            id: plate
            anchors.fill: parent
            radius: height / 2
            color: Qt.rgba(0.02, 0.022, 0.03, 0.97)
            border.color: Qt.rgba(0.1, 0.105, 0.12, 0.97)
            border.width: 1
            shadow.size: 14
            shadow.yOffset: 3
            shadow.color: Qt.rgba(0, 0, 0, 0.5)
        }

        // ---- O tubo -----------------------------------------------------------
        Item {
            id: tube
            readonly property real inset: 4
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
                    strokeColor: Qt.rgba(1, 1, 1, 0.1)
                    strokeWidth: 2.4
                    fillColor: "transparent"
                    PathRectangle { width: tube.width; height: tube.height; radius: tube.r }
                }
            }

            // A luz: do traço mais largo e fraco ao núcleo. Os alfas foram
            // escolhidos para a soma cair suave (sem degrau visível) e
            // zerar na borda do traço mais largo.
            Repeater {
                model: [
                    { w: 30, a: 0.035, core: false },
                    { w: 21, a: 0.055, core: false },
                    { w: 13, a: 0.1, core: false },
                    { w: 7.5, a: 0.2, core: false },
                    { w: 4, a: 0.5, core: false },
                    { w: 2.4, a: 1, core: false },
                    { w: 1.1, a: 1, core: true }
                ]
                Shape {
                    id: glowLayer
                    required property var modelData
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    opacity: s.power
                    ShapePath {
                        strokeColor: Qt.alpha(glowLayer.modelData.core ? s.cCore : s.c, glowLayer.modelData.a)
                        strokeWidth: glowLayer.modelData.w
                        fillColor: "transparent"
                        PathRectangle { width: tube.width; height: tube.height; radius: tube.r }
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
                    readonly property real d: head ? 30 : 22 - index * 0.8
                    readonly property point p: tube.pointAt(s.run - index * 4)
                    x: p.x - d / 2
                    y: p.y - d / 2
                    width: d
                    height: d
                    opacity: s.working ? s.power * (head ? 1 : 0.9 * Math.pow(1 - index / 16, 1.3)) : 0
                    Behavior on opacity { NumberAnimation { duration: 200 } }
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
                            GradientStop { position: 0; color: spark.head ? Qt.alpha("#ffffff", 0.95) : Qt.alpha(s.cCore, 0.5) }
                            GradientStop { position: 0.14; color: spark.head ? Qt.alpha(s.cCore, 0.85) : Qt.alpha(s.c, 0.45) }
                            GradientStop { position: 0.38; color: Qt.alpha(s.c, 0.35) }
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
            x: tube.x + tube.r - width / 2
            anchors.verticalCenter: parent.verticalCenter
            width: 24
            height: 24
            readonly property bool marked: s.success || s.error || s.notice

            // Gravando: um ponto aceso que pulsa com a voz.
            Shape {
                id: dot
                readonly property real d: 30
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
                        GradientStop { position: 0; color: s.cCore }
                        GradientStop { position: 0.17; color: s.cCore }
                        GradientStop { position: 0.24; color: Qt.alpha(s.c, 0.85) }
                        GradientStop { position: 0.45; color: Qt.alpha(s.c, 0.2) }
                        GradientStop { position: 1; color: Qt.alpha(s.c, 0) }
                    }
                    PathRectangle { width: dot.d; height: dot.d; radius: dot.d / 2 }
                }
            }

            // Arco (preparando, trabalhando) e os símbolos do desfecho,
            // desenhados como tubo também: traço largo fraco, traço da cor e
            // núcleo claro.
            Repeater {
                model: [
                    { w: 8, a: 0.16, core: false },
                    { w: 4.5, a: 0.38, core: false },
                    { w: 2.2, a: 1, core: false },
                    { w: 0.9, a: 1, core: true }
                ]
                Shape {
                    id: glyph
                    required property var modelData
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    opacity: s.power
                    readonly property color ink: Qt.alpha(modelData.core ? s.cCore : s.c, modelData.a)
                    readonly property bool arc: s.preparing || s.working

                    ShapePath {
                        strokeColor: glyph.arc ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathAngleArc {
                            centerX: 12
                            centerY: 12
                            radiusX: 9
                            radiusY: 9
                            startAngle: s.live ? s.spin : 30
                            sweepAngle: 250
                        }
                    }
                    ShapePath {
                        strokeColor: s.success ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        PathPolyline { path: [Qt.point(5.5, 12.5), Qt.point(10, 17), Qt.point(18.5, 7.5)] }
                    }
                    ShapePath {
                        strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: s.notice ? [Qt.point(12, 10.5), Qt.point(12, 18.5)] : [Qt.point(12, 5), Qt.point(12, 14)] }
                    }
                    ShapePath {
                        strokeColor: s.error || s.notice ? glyph.ink : "transparent"
                        strokeWidth: glyph.modelData.w + 0.8
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        PathPolyline { path: s.notice ? [Qt.point(12, 5.6), Qt.point(12, 5.7)] : [Qt.point(12, 18.6), Qt.point(12, 18.7)] }
                    }
                }
            }
        }

        // ---- Barras espelhadas ---------------------------------------------
        // Em cima da linha do meio, a luz; embaixo, o reflexo dela, mais
        // fraco — como neon sobre um balcão escuro. Cada barra é um traço
        // largo translúcido (o brilho) com um núcleo fino claro.
        Item {
            id: bars
            readonly property int count: 28
            readonly property real slot: 7
            x: 54
            width: count * slot - (slot - 3)
            height: body.height
            opacity: s.recording ? s.power : 0
            Behavior on opacity { NumberAnimation { duration: 180 } }
            visible: opacity > 0

            // A linha do meio: um fio de luz que se apaga nas pontas.
            Rectangle {
                x: -6
                width: bars.width + 12
                height: 1
                y: bars.height / 2 - 0.5
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(s.c, 0) }
                    GradientStop { position: 0.5; color: Qt.alpha(s.c, 0.4) }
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
                    /// Meia altura (para cada lado da linha do meio).
                    readonly property real half: 2 + s.shownLevel * 17 * envelope * speech
                    x: index * bars.slot
                    width: 3
                    height: bars.height
                    readonly property real mid: height / 2

                    // Luz (em cima).
                    Rectangle {
                        x: -2
                        y: bar.mid - 1 - bar.half - 2
                        width: 7
                        height: bar.half + 4
                        radius: 3.5
                        color: Qt.alpha(s.c, 0.3)
                    }
                    Rectangle {
                        x: 0.3
                        y: bar.mid - 1 - bar.half
                        width: 2.4
                        height: bar.half
                        radius: 1.2
                        color: s.cCore
                    }
                    // Reflexo (embaixo): a mesma barra, mais fraca e mais curta.
                    Rectangle {
                        x: -2
                        y: bar.mid + 1 - 2
                        width: 7
                        height: bar.half * 0.8 + 4
                        radius: 3.5
                        color: Qt.alpha(s.c, 0.14)
                    }
                    Rectangle {
                        x: 0.3
                        y: bar.mid + 1
                        width: 2.4
                        height: bar.half * 0.8
                        radius: 1.2
                        color: Qt.alpha(s.c, 0.6)
                    }
                }
            }
        }

        // ---- Texto ----------------------------------------------------------
        // Brilho do texto: cópias com alfa baixo, deslocadas 1 px em volta
        // (e 2 px nas diagonais, mais fracas). Texto de verdade, nítido em
        // qualquer tamanho; a cópia some junto com a energia do tubo.
        Item {
            id: caption
            x: s.recording ? bars.x + bars.width + 16 : bars.x
            Behavior on x { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
            width: body.width - x - 30
            height: body.height

            Repeater {
                model: [
                    { dx: -1, dy: 0, a: 0.3 }, { dx: 1, dy: 0, a: 0.3 },
                    { dx: 0, dy: -1, a: 0.3 }, { dx: 0, dy: 1, a: 0.3 },
                    { dx: -1.5, dy: -1.5, a: 0.12 }, { dx: 1.5, dy: -1.5, a: 0.12 },
                    { dx: -1.5, dy: 1.5, a: 0.12 }, { dx: 1.5, dy: 1.5, a: 0.12 }
                ]
                Text {
                    required property var modelData
                    x: modelData.dx
                    y: (caption.height - height) / 2 + modelData.dy
                    width: caption.width
                    text: s.label
                    color: Qt.alpha(s.c, modelData.a * s.power)
                    font: mainText.font
                    elide: Text.ElideRight
                }
            }
            Text {
                id: mainText
                anchors.verticalCenter: parent.verticalCenter
                width: caption.width
                text: s.label
                color: s.cText
                opacity: 0.4 + 0.6 * s.power
                font.pixelSize: 14
                font.weight: Font.DemiBold
                font.letterSpacing: 0.4
                // Algarismos de largura igual: o tempo não treme a cada décimo.
                font.features: { "tnum": 1 }
                elide: Text.ElideRight
            }
        }
    }
}
