import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles

/*
 * Vidro claro: pílula branca e fosca, feita para papéis de parede claros.
 * Corpo branco translúcido com gradiente vertical (o alto pega mais luz),
 * filete interno branco que desenha a espessura do vidro, contorno opaco
 * finíssimo e sombra grande, suave e de alfa baixo — o jeito dos painéis
 * claros do macOS e do Windows 11, sem o desfoque (que a cápsula não tem).
 *
 * À esquerda, um selo conta o estado: ponto com halo gravando, arco girando
 * preparando, três pontos que quicam trabalhando, visto, "!" e "i" em selos
 * de cor suave no fim. No meio, barras em cápsula num gradiente da cor
 * escolhida até um tom mais claro; à direita, o tempo em algarismos
 * tabulares.
 *
 * Tudo é forma, gradiente de Shapes ou o ShadowedRectangle: aparece igual no
 * renderizador por software, sem MultiEffect, e o texto nunca vai a textura.
 */
CapsuleStyle {
    id: s

    implicitWidth: 330
    implicitHeight: 60

    // ---- Paleta -----------------------------------------------------------
    /// Texto escuro sobre o branco: contraste de ~15:1, legível nos dois fundos
    /// porque o corpo (84 % de branco) é que dá o fundo do texto.
    readonly property color ink: "#1d1b2c"
    readonly property color inkSoft: "#6b6880"
    /// A ponta clara do gradiente das barras: a cor escolhida, mais clara e
    /// um pouco menos saturada, para não virar néon sobre o branco.
    readonly property color accentLight: Styles.mix(s.accent, "#ffffff", 0.48)
    /// Cor do selo e do texto por fase. O verde, o vermelho e o âmbar de
    /// estado do surr são claros demais para texto sobre branco; aqui eles
    /// escurecem, mantendo a família da cor.
    readonly property color badgeTone: s.success ? "#2f9e5b" : (s.error ? "#d43a48" : (s.notice ? "#c28a0e" : s.tone))
    readonly property color captionColor: s.error ? "#b42331" : (s.notice ? "#7a5600" : s.ink)

    // ---- Tempo e nível suavizado ------------------------------------------
    property real t: 0
    /// O nível sobe rápido e desce devagar: as barras não piscam entre sílabas.
    property real lv: 0
    FrameAnimation {
        running: s.animating && (s.listening || s.working)
        onTriggered: {
            s.t += frameTime
            const target = s.recording ? s.level : 0
            const k = target > s.lv ? 0.32 : 0.07
            s.lv += (target - s.lv) * k
        }
    }
    // Parada (miniatura): um instante fixo e bonito da gravação.
    readonly property real shownLevel: s.live ? lv : (s.recording ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.15

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        opacity: s.shown ? 1 : 0
        scale: s.shown ? 1 : 0.94
        transform: Translate {
            id: nudge
            y: s.shown ? 0 : 8
            Behavior on y { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 260; easing.type: Easing.OutBack; easing.overshoot: 1.3 } }

        // Erro: um "não" curtinho, de lado.
        SequentialAnimation {
            id: nope
            NumberAnimation { target: nudge; property: "x"; to: -4; duration: 55 }
            NumberAnimation { target: nudge; property: "x"; to: 3; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: -1.5; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: 0; duration: 80 }
        }
        Connections {
            target: s
            function onErrorChanged() {
                if (s.error && s.live) {
                    nope.restart()
                }
            }
        }

        // Sombra de contato: curta e um pouco mais densa, assenta a pílula.
        // Corpo transparente: só a sombra conta aqui.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            shadow.size: 6
            shadow.yOffset: 2
            shadow.color: Qt.rgba(0.10, 0.08, 0.22, 0.10)
        }

        // Vidro: 87 % de branco (no fundo escuro, menos que isso vira cinza
    // sujo; no claro, mais que isso some o ar de vidro). A sombra grande e azulada (alfa 0,16) se apaga em
        // 18 + 4 = 22 px, dentro da folga de 24 px da janela. A borda vem
        // opaca e já misturada: o ShadowedRectangle a pinta sobre a sombra,
        // e uma borda translúcida deixaria o papel de parede vazar num anel.
        Kirigami.ShadowedRectangle {
            id: glass
            anchors.fill: parent
            radius: height / 2
            color: Qt.rgba(0.972, 0.970, 0.988, 0.87)
            border.width: 1
            border.color: "#d6d3e4"
            shadow.size: 18
            shadow.yOffset: 4
            shadow.color: Qt.rgba(0.14, 0.11, 0.32, 0.16)
        }

        // Luz de cima: o alto do vidro mais claro, sumindo até o meio.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: 0
                    y2: body.height
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.62) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.12) }
                    GradientStop { position: 1; color: Qt.rgba(0.93, 0.92, 0.97, 0.10) }
                }
                PathRectangle { x: 1; y: 1; width: body.width - 2; height: body.height - 2; radius: (body.height - 2) / 2 }
            }
        }

        // Filete interno: a espessura do vidro. Anel de 1 px (par-ímpar),
        // branco forte em cima e quase sumido embaixo, logo dentro do contorno.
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
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.95) }
                    GradientStop { position: 0.45; color: Qt.rgba(1, 1, 1, 0.35) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0.55) }
                }
                PathRectangle { x: 1; y: 1; width: rim.width - 2; height: rim.height - 2; radius: (rim.height - 2) / 2 }
                PathRectangle { x: 2; y: 2; width: rim.width - 4; height: rim.height - 4; radius: (rim.height - 4) / 2 }
            }
        }

        // ---- Selo de estado ------------------------------------------------
        Item {
            id: badge
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            width: 28
            height: 28

            // Halo do ponto de gravação: respira com a voz. Gradiente num
            // círculo que zera exatamente na borda dele (sem aresta).
            Shape {
                id: halo
                anchors.centerIn: parent
                width: 40
                height: 40
                visible: s.listening
                preferredRendererType: Shape.CurveRenderer
                opacity: s.recording ? 0.45 + s.shownLevel * 0.55 : 0.3
                scale: s.recording ? 0.7 + s.shownLevel * 0.4 : 0.6
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: 20
                        centerY: 20
                        focalX: 20
                        focalY: 20
                        centerRadius: 20
                        GradientStop { position: 0; color: Qt.alpha(s.accent, 0.42) }
                        GradientStop { position: 0.5; color: Qt.alpha(s.accent, 0.16) }
                        GradientStop { position: 1; color: Qt.alpha(s.accent, 0) }
                    }
                    PathRectangle { width: 40; height: 40; radius: 20 }
                }
            }

            // Ponto: forma com gradiente (o Rectangle com gradiente sai
            // octogonal nesse tamanho no renderizador por software).
            Shape {
                anchors.centerIn: parent
                width: 11
                height: 11
                visible: s.listening
                preferredRendererType: Shape.CurveRenderer
                scale: s.preparing ? 0.72 : 1
                Behavior on scale { NumberAnimation { duration: 220; easing.type: Easing.OutBack } }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: 4
                        centerY: 3.5
                        focalX: 4
                        focalY: 3.5
                        centerRadius: 9
                        GradientStop { position: 0; color: Styles.mix(s.accent, "#ffffff", 0.35) }
                        GradientStop { position: 1; color: s.accent }
                    }
                    PathRectangle { width: 11; height: 11; radius: 5.5 }
                }
            }

            // Preparando: um arco fino gira em volta do ponto.
            Shape {
                anchors.centerIn: parent
                width: 24
                height: 24
                visible: s.preparing
                preferredRendererType: Shape.CurveRenderer
                RotationAnimation on rotation {
                    running: s.preparing && s.animating
                    from: 0
                    to: 360
                    duration: 950
                    loops: Animation.Infinite
                }
                ShapePath {
                    strokeColor: Qt.alpha(s.accent, 0.85)
                    strokeWidth: 1.8
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: 12
                        centerY: 12
                        radiusX: 10
                        radiusY: 10
                        startAngle: -90
                        sweepAngle: 250
                    }
                }
            }

            // Trabalhando: três pontos que quicam, um atrás do outro.
            Row {
                anchors.centerIn: parent
                spacing: 3.5
                visible: s.working
                Repeater {
                    model: 3
                    Rectangle {
                        id: hop
                        required property int index
                        width: 6
                        height: 6
                        radius: 3
                        color: s.tone
                        // Cada ponto quica meio-seno, defasado do vizinho.
                        readonly property real phaseT: s.shownTime * 5.2 - index * 0.9
                        readonly property real lift: Math.max(0, Math.sin(phaseT))
                        y: -lift * 5
                        opacity: 0.55 + lift * 0.45
                    }
                }
            }

            // Selo do fim: disco de cor suave, com o sinal na cor forte.
            Shape {
                id: seal
                anchors.centerIn: parent
                width: 26
                height: 26
                visible: s.success || s.error || s.notice
                preferredRendererType: Shape.CurveRenderer
                scale: visible ? 1 : 0.6
                Behavior on scale { NumberAnimation { duration: 280; easing.type: Easing.OutBack; easing.overshoot: 2 } }
                ShapePath {
                    strokeColor: Qt.alpha(s.badgeTone, 0.28)
                    strokeWidth: 1
                    fillColor: Qt.alpha(s.badgeTone, 0.14)
                    PathRectangle { x: 0.5; y: 0.5; width: 25; height: 25; radius: 12.5 }
                }
                // Visto desenhado (o glifo ✓ muda de fonte para fonte).
                ShapePath {
                    strokeColor: s.success ? s.badgeTone : "transparent"
                    strokeWidth: 2.2
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    startX: 8
                    startY: 13.4
                    PathLine { x: 11.6; y: 17 }
                    PathLine { x: 18.4; y: 9.4 }
                }
                Text {
                    anchors.centerIn: parent
                    visible: s.error || s.notice
                    text: s.error ? "!" : "i"
                    color: s.badgeTone
                    font.pixelSize: 14
                    font.weight: Font.Black
                }
            }
        }

        // ---- Barras -----------------------------------------------------------
        // 26 barras em cápsula, do tom da cor escolhida (esquerda) até o mais
        // claro (direita), espelhadas na linha do meio. Cor chapada por barra:
        // o Rectangle com gradiente sairia octogonal no software.
        Row {
            id: bars
            x: 56
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3
            readonly property int count: 26
            // Só gravando: preparando, o texto ocupa o lugar (as barras
            // apagadas e o "Preparando…" disputavam a mesma faixa).
            opacity: s.recording ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 180 } }

            Repeater {
                model: bars.count
                Rectangle {
                    required property int index
                    readonly property real u: index / (bars.count - 1)
                    /// Mais alta no meio, como uma voz.
                    readonly property real envelope: Math.pow(Math.sin(Math.PI * (0.1 + 0.8 * u)), 1.2)
                    readonly property real speech: {
                        const tt = s.shownTime
                        return 0.56 + 0.24 * Math.sin(tt * 6.0 - index * 0.42)
                                + 0.14 * Math.sin(tt * 2.4 + index * 0.27)
                                + 0.06 * Math.sin(tt * 12.5 - index * 0.8)
                    }
                    width: 3.5
                    radius: 1.75
                    anchors.verticalCenter: parent.verticalCenter
                    height: s.recording ? 3.5 + s.shownLevel * 30 * envelope * speech : 3.5
                    color: Styles.mix(s.accent, s.accentLight, u)
                    Behavior on height {
                        enabled: !s.live || !s.recording
                        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                    }
                }
            }
        }

        // ---- Texto --------------------------------------------------------------
        // Gravando, o tempo fica à direita, em algarismos de largura igual
        // (não treme a cada décimo); nas outras fases o texto vem para perto
        // do selo e ocupa o resto da pílula, com elide.
        Text {
            id: caption
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: 0.5
            readonly property real leftX: 54
            readonly property real rightMargin: 24
            x: s.recording ? parent.width - rightMargin - width : leftX
            // Largura fixa no tempo (alinhado à direita): depender do implicitWidth
            // dava laço de ligação na troca de fonte entre as fases.
            width: s.recording ? 100 : parent.width - leftX - rightMargin
            horizontalAlignment: s.recording ? Text.AlignRight : Text.AlignLeft
            text: s.label
            color: s.preparing ? s.inkSoft : s.captionColor
            font.pixelSize: s.recording ? 14 : 13
            font.weight: s.recording ? Font.Medium : Font.DemiBold
            font.letterSpacing: s.recording ? 0.2 : 0
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
        }
    }
}
