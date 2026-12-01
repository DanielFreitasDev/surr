import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles

/*
 * Terminal: um pedaço de monitor de fósforo verde. Retângulo preto
 * esverdeado de cantos pouco arredondados, borda fina na cor da cápsula,
 * letra de máquina e um cursor de bloco piscando no fim da linha.
 *
 * Cada fase é uma linha de console, no jeito do boot do Linux:
 *   INIT mic |              preparando (o caractere gira)
 *   ● REC 00:03.2 ▂▅▇█▆▃…   gravando, com medidor de nível em células
 *   / transcrevendo...      trabalhando (gira, e as reticências andam)
 *   [ OK ] Pronto           [ERRO] mensagem           [AVISO] mensagem
 *
 * O CRT é sugerido, nunca às custas da leitura: linhas de varredura a cada
 * 3 px com 6 % de alfa, um clarão no centro do vidro, brilho de fósforo
 * feito de cópias do texto deslocadas 1 px com alfa baixo (sem MultiEffect
 * nem layer: o texto continua vetorial e nítido no tamanho Grande) e a
 * entrada de televisão velha, que abre de uma linha para o quadro inteiro.
 *
 * Tudo funciona no renderizador por software: só Text, Rectangle, Shapes e
 * o ShadowedRectangle.
 */
CapsuleStyle {
    id: s

    implicitWidth: 360
    implicitHeight: 56

    // ---- Paleta -----------------------------------------------------------
    readonly property color screen: "#07100a"
    /// O texto comum: a cor da cápsula clareada, como o fósforo aceso. Pura
    /// (#33ff66) ela ofusca em blocos grandes de texto.
    readonly property color phosphor: Styles.mix(s.accent, "#ffffff", 0.32)
    /// Cores de estado próprias: as do surr (#4caf72, #e05252) somem no preto.
    readonly property color okColor: "#5af78e"
    readonly property color errColor: "#ff5f56"
    readonly property color warnColor: "#ffbd2e"
    /// A cor que manda em cada fase: borda, brilho, etiqueta e cursor.
    readonly property color lineColor: s.success ? okColor : (s.error ? errColor : (s.notice ? warnColor : s.accent))
    readonly property string monoFamily: "monospace"

    // ---- Relógio ------------------------------------------------------------
    /// Um tique a cada 90 ms move tudo que anda em passos (como um terminal
    /// de verdade, nada aqui desliza): o caractere que gira, as reticências,
    /// o cursor e o ponto do REC. Parado (miniatura), o tique fica em 0: cursor
    /// aceso, ponto aceso.
    property int tick: 0
    Timer {
        interval: 90
        repeat: true
        running: s.animating
        onTriggered: s.tick = (s.tick + 1) % 1200
    }
    /// O tique que vale: parado, sempre 0 (o relógio guarda o último valor
    /// da prévia animada, e a miniatura sairia com o cursor apagado).
    readonly property int shownTick: s.live ? s.tick : 0
    readonly property var spinFrames: ["|", "/", "-", "\\"]
    readonly property string spin: spinFrames[s.shownTick % 4]
    /// Reticências de largura fixa (monoespaçada): o cursor não pula.
    readonly property string dots: ["   ", ".  ", ".. ", "..."][Math.floor(s.shownTick / 4) % 4]
    readonly property bool blinkOn: Math.floor(s.shownTick / 6) % 2 === 0

    /// "00:03.2", a partir de `seconds` (o rótulo pronto vem como "3.2 s").
    function clock(sec) {
        const v = Math.max(0, sec)
        const m = Math.floor(v / 60)
        const r = v - m * 60
        const ss = Math.floor(r)
        const d = Math.floor((r - ss) * 10)
        return (m < 10 ? "0" : "") + m + ":" + (ss < 10 ? "0" : "") + ss + "." + d
    }

    readonly property string workName: s.work === "loading" ? "carregando modelo"
                                      : (s.work === "refining" ? "refinando" : "transcrevendo")

    // ---- Nível do medidor -------------------------------------------------
    property real t: 0
    property real lv: 0
    FrameAnimation {
        running: s.animating && s.recording
        onTriggered: {
            s.t += frameTime
            const k = s.level > s.lv ? 0.35 : 0.08
            s.lv += (s.level - s.lv) * k
        }
    }
    readonly property real shownLevel: s.live ? lv : (s.recording ? s.level : 0)
    readonly property real shownTime: s.live ? t : 1.6

    /*
     * Um trecho de texto com brilho de fósforo: quatro cópias deslocadas
     * 1 px, com alfa baixo, embaixo do texto nítido. Componente sem acesso
     * aos ids do arquivo, por isso recebe tudo por propriedade.
     */
    component Phosphor: Item {
        id: g
        property string text
        property color color
        property string family
        property bool bold: false
        /// Largura máxima: passou disso, elide.
        property real maxWidth: 10000
        readonly property real glowAlpha: 0.16

        implicitWidth: Math.min(core.implicitWidth, maxWidth)
        implicitHeight: core.implicitHeight
        visible: text !== ""

        Repeater {
            model: [[-1, 0], [1, 0], [0, -1], [0, 1]]
            Text {
                required property var modelData
                x: modelData[0]
                y: modelData[1]
                width: g.width
                text: g.text
                color: Qt.alpha(g.color, g.glowAlpha)
                font: core.font
                elide: Text.ElideRight
            }
        }
        Text {
            id: core
            width: g.width
            text: g.text
            color: g.color
            font.family: g.family
            font.pixelSize: 13
            font.weight: g.bold ? Font.Bold : Font.Medium
            elide: Text.ElideRight
        }
    }

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        // Entrada de televisão velha: abre de uma linha fina para o quadro.
        opacity: s.shown ? 1 : 0
        transform: Scale {
            origin.x: body.width / 2
            origin.y: body.height / 2
            xScale: s.shown ? 1 : 0.86
            yScale: s.shown ? 1 : 0.05
            Behavior on xScale { NumberAnimation { duration: 230; easing.type: Easing.OutCubic } }
            Behavior on yScale { NumberAnimation { duration: 210; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: 120 } }

        // Brilho do fósforo vazando em volta do vidro, na cor da fase. Gradiente
        // num quadrado que zera no círculo inscrito, achatado na elipse: numa
        // forma achatada ele acabaria antes de zerar e a borda apareceria reta.
        // Passa 18 px em cima e embaixo, dentro da folga de 24 px.
        Shape {
            id: aura
            readonly property real d: 200
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: aura.d / 2
                    centerY: aura.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: aura.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.lineColor, 0.20) }
                    GradientStop { position: 0.6; color: Qt.alpha(s.lineColor, 0.09) }
                    GradientStop { position: 1; color: Qt.alpha(s.lineColor, 0) }
                }
                PathRectangle { width: aura.d; height: aura.d }
            }
            transform: Scale {
                origin.x: aura.d / 2
                origin.y: aura.d / 2
                xScale: (body.width + 56) / aura.d
                yScale: (body.height + 36) / aura.d
            }
        }

        // O vidro. A borda vem opaca, já misturada ao preto (o ShadowedRectangle
        // a pinta sobre a sombra, e translúcida ela deixaria o fundo vazar).
        Kirigami.ShadowedRectangle {
            id: glass
            anchors.fill: parent
            radius: 8
            color: Qt.rgba(0.027, 0.063, 0.039, 0.94)
            border.width: 1
            border.color: Styles.mix(s.screen, s.lineColor, 0.35)
            shadow.size: 14
            shadow.yOffset: 4
            shadow.color: Qt.rgba(0, 0, 0, 0.5)
            Behavior on border.color { ColorAnimation { duration: 160 } }
        }

        // Clarão no centro do tubo: o meio do CRT é mais aceso que os cantos.
        Shape {
            id: bloom
            readonly property real d: 100
            anchors.centerIn: parent
            width: d
            height: d
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: bloom.d / 2
                    centerY: bloom.d / 2
                    focalX: centerX
                    focalY: centerY
                    centerRadius: bloom.d / 2
                    GradientStop { position: 0; color: Qt.alpha(s.lineColor, 0.09) }
                    GradientStop { position: 1; color: Qt.alpha(s.lineColor, 0) }
                }
                PathRectangle { width: bloom.d; height: bloom.d }
            }
            transform: Scale {
                origin.x: bloom.d / 2
                origin.y: bloom.d / 2
                xScale: (body.width - 4) / bloom.d
                yScale: (body.height - 4) / bloom.d
            }
        }

        // Linhas de varredura: um traço de 1 px a cada 3 px, 6 % de alfa. Perto
        // dos cantos o traço encolhe para acompanhar o arredondado (um clip
        // seria retangular e o traço sairia pelo canto).
        Repeater {
            // Antes do layout a altura é 0: o modelo não pode ficar negativo.
            model: Math.max(0, Math.floor((body.height - 4) / 3))
            Rectangle {
                required property int index
                readonly property real cy: 2.5 + index * 3
                readonly property real edge: Math.min(cy, body.height - cy)
                readonly property real r: glass.radius
                readonly property real inset: edge >= r ? 1.5 : 1.5 + r - Math.sqrt(r * r - (r - edge) * (r - edge))
                x: inset
                y: cy - 0.5
                width: body.width - 2 * inset
                height: 1
                color: Qt.alpha(s.lineColor, 0.06)
            }
        }

        // ---- A linha do console ---------------------------------------------
        Row {
            id: line
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            readonly property real room: body.width - 32

            // Ponto do REC (pisca em passos) ou o caractere que gira.
            Phosphor {
                id: lead
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                bold: true
                color: s.lineColor
                opacity: s.recording && !s.blinkOn ? 0.25 : 1
                text: s.recording ? "●" : (s.working ? s.spin : "")
            }
            Phosphor {
                id: tag
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                bold: true
                color: s.lineColor
                text: s.preparing ? "INIT" : s.recording ? "REC" : s.success ? "[ OK ]"
                      : s.error ? "[ERRO]" : s.notice ? "[AVISO]" : ""
            }
            Phosphor {
                id: msg
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                color: s.error ? s.errColor : (s.notice ? Styles.mix(s.warnColor, "#ffffff", 0.4) : s.phosphor)
                text: s.preparing ? "mic " + s.spin
                      : s.recording ? s.clock(s.seconds)
                      : s.working ? s.workName + s.dots
                      : s.label
                // O que sobra da linha depois das outras peças: mensagem
                // longa elide, nunca estica o terminal.
                maxWidth: Math.max(40, line.room - (lead.visible ? lead.width + line.spacing : 0)
                                   - (tag.visible ? tag.width + line.spacing : 0)
                                   - (meter.visible ? meter.width + line.spacing : 0)
                                   - cursor.width - line.spacing)
            }

            // Medidor em células: 16 colunas, cada uma com 8 degraus (como os
            // blocos ▁▂▃▄▅▆▇█), sobre um trilho apagado.
            Row {
                id: meter
                anchors.verticalCenter: parent.verticalCenter
                visible: s.recording
                spacing: 2
                readonly property int cells: 16
                readonly property real cellHeight: 18

                Repeater {
                    model: meter.cells
                    Item {
                        id: cell
                        required property int index
                        readonly property real u: index / (meter.cells - 1)
                        readonly property real envelope: 0.45 + 0.55 * Math.sin(Math.PI * (0.08 + 0.84 * u))
                        readonly property real speech: {
                            const tt = s.shownTime
                            return 0.55 + 0.25 * Math.sin(tt * 7.0 - index * 0.55)
                                    + 0.14 * Math.sin(tt * 3.1 + index * 0.33)
                                    + 0.06 * Math.sin(tt * 13.0 - index * 1.1)
                        }
                        /// Degraus acesos, de 1 a 8 (sempre um aceso: o
                        /// medidor nunca some, só baixa).
                        readonly property int steps: Math.max(1, Math.min(8, Math.round(s.shownLevel * 13 * envelope * speech)))

                        width: 6
                        height: meter.cellHeight

                        Rectangle {
                            anchors.fill: parent
                            color: Qt.alpha(s.lineColor, 0.10)
                        }
                        // Halo da célula acesa (fósforo).
                        Rectangle {
                            x: -1
                            width: parent.width + 2
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: -1
                            height: cell.steps * 2.25 + 2
                            color: Qt.alpha(s.lineColor, 0.16)
                        }
                        Rectangle {
                            width: parent.width
                            anchors.bottom: parent.bottom
                            height: cell.steps * 2.25
                            color: s.lineColor
                        }
                    }
                }
            }

            // Cursor de bloco: pisca em passos só animando; parado, aceso.
            Rectangle {
                id: cursor
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 1
                width: 8
                height: 15
                color: s.lineColor
                opacity: s.blinkOn ? 0.9 : 0
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -1
                    z: -1
                    color: Qt.alpha(s.lineColor, 0.18)
                }
            }
        }
    }
}
