import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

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
 * Escura: o CRT de sempre. Clara: a releitura "LCD", um painel de cristal
 * líquido refletivo (verde-acinzentado pálido) com a tinta em verde-escuro,
 * a mesma letra, o mesmo cursor piscando e o mesmo "liga". LCD não emite
 * luz: no claro não há aura, clarão nem halo do fósforo, só uma sombra
 * interna sutil no alto do vidro (o painel fica um pouco para dentro da
 * moldura) e as linhas, agora as fileiras de pixels do cristal. As cores de
 * estado são as da janela (s.tone), como num terminal ANSI: pronto em
 * verde-água, erro em vermelho, aviso em âmbar, trabalhando em azul.
 *
 * Grade de pixels: toda medida passa por px(); as células do medidor acendem
 * em alturas inteiras, e as linhas de varredura são fios de 1 px físico.
 *
 * Tudo funciona no renderizador por software: só Text, Rectangle, Shapes e
 * o ShadowedRectangle.
 */
CapsuleStyle {
    id: s

    designWidth: 360
    designHeight: 56

    // ---- Paleta -----------------------------------------------------------
    /// O fundo da tela: o preto esverdeado do CRT, ou o cristal do LCD
    /// (#e2e8d8, verde-acinzentado pálido: 1,25:1 contra o branco, por isso
    /// a moldura e a sombra é que o separam de um papel de parede claro).
    readonly property color screen: s.dark ? "#07100a" : "#e2e8d8"
    /// O vidro do CRT deixa 6 % do papel de parede passar; o LCD é opaco.
    readonly property color glassColor: s.dark ? Qt.rgba(0.027, 0.063, 0.039, 0.94) : s.screen
    /// O pior fundo do texto: a fileira de varredura sobre o pior vidro. A
    /// linha passa a cada 3 px por trás das letras: no CRT acende 6 % (sobre
    /// o vidro composto no papel branco, #161e19), no LCD escurece 4 %. A
    /// conta usa a tinta mais forte que a linha pode ter (branco no CRT,
    /// preto no LCD), que nenhuma fase passa. Medido em
    /// tools/capsulas/tst_contraste.qml: com o cristal liso, "[ERRO]" e
    /// "[ OK ]" ficavam a 4,3:1 nas fileiras da linha.
    readonly property color worstScreen: s.dark ? Styles.mix("#161e19", "#ffffff", 0.06)
                                                : Styles.mix(s.screen, "#000000", 0.04)
    /// A cor que manda em cada fase (borda, brilho, etiqueta e cursor): o tom
    /// do estado, a 4,5:1 sobre a tela (é texto: "REC", "[ OK ]"). O verde
    /// do catálogo sai igual no escuro e #007726 no LCD.
    readonly property color lineColor: s.atLeast(s.tone, s.worstScreen, 4.5)
    /// O texto comum. Escuro: a cor da cápsula clareada, como o fósforo
    /// aceso (pura, #33ff66, ela ofusca em blocos grandes de texto). Claro: o
    /// mesmo verde mais fundo que a etiqueta, a 7:1 até na fileira da linha,
    /// como o segmento escuro do cristal.
    readonly property color phosphor: s.dark ? s.atLeast(Styles.mix(s.accent, "#ffffff", 0.32), s.worstScreen, 4.5)
                                             : s.atLeast(s.accent, s.worstScreen, 7.0)
    /// O LCD não emite luz: sem brilho em volta do texto e das células.
    readonly property bool glows: s.dark
    readonly property string monoFamily: "monospace"

    /// A cor `c` com contraste `target` sobre `bg`: o mesmo matiz, a
    /// luminosidade movida só o necessário, para cima no escuro e para baixo
    /// no claro (Tokens.legibleOn).
    function atLeast(c, bg, target) {
        return Tokens.legibleOn(c, bg, target, s.dark)
    }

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
        property int pixelSize: 13
        /// Largura máxima: passou disso, elide.
        property real maxWidth: 10000
        /// Alfa das cópias de brilho; 0 no LCD, que não brilha.
        property real glowAlpha: 0.16

        implicitWidth: Math.min(core.implicitWidth, maxWidth)
        implicitHeight: core.implicitHeight
        visible: text !== ""

        Repeater {
            model: [[-1, 0], [1, 0], [0, -1], [0, 1]]
            Text {
                required property var modelData
                visible: g.glowAlpha > 0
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
            font.pixelSize: g.pixelSize
            font.weight: g.bold ? Font.Bold : Font.Medium
            elide: Text.ElideRight
        }
    }

    // ---- Corpo --------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent

        // Entrada de televisão velha: abre de uma linha fina para o quadro.
        // É a identidade do estilo (o tubo que liga) e fica, no lugar do
        // "pop" comum; só os tempos vêm da tabela (a altura abre no "rise",
        // a largura termina no "pop", sem passar do ponto).
        opacity: s.shown ? 1 : 0
        transform: Scale {
            origin.x: body.width / 2
            origin.y: body.height / 2
            xScale: s.shown ? 1 : 0.86
            yScale: s.shown ? 1 : 0.05
            Behavior on xScale { NumberAnimation { duration: s.motion.pop; easing.type: Easing.OutCubic } }
            Behavior on yScale { NumberAnimation { duration: s.motion.rise; easing.type: Easing.OutCubic } }
        }
        Behavior on opacity { NumberAnimation { duration: s.motion.fade; easing.type: Easing.OutCubic } }

        // Brilho do fósforo vazando em volta do vidro, na cor da fase. Gradiente
        // num quadrado que zera no círculo inscrito, achatado na elipse: numa
        // forma achatada ele acabaria antes de zerar e a borda apareceria reta.
        // Passa 18 px em cima e embaixo, dentro da folga de 24 px. Só no CRT.
        Shape {
            id: aura
            readonly property real d: s.px(200)
            visible: s.glows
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
                xScale: (body.width + s.px(56)) / aura.d
                yScale: (body.height + s.px(36)) / aura.d
            }
        }

        // Sombra ambiente, em camada própria por baixo, de corpo transparente
        // (o CRT é translúcido, e um segundo corpo o deixaria opaco). Uma luz
        // só, de cima, na tinta violeta dos tokens: era preto chapado a 50 %.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: glass.radius
            color: "transparent"
            shadow.size: s.px(Tokens.shadowSize(s.dark, "ambient"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "ambient"))
            shadow.color: Tokens.shadowColor(s.dark, "ambient")
        }
        // O vidro, a moldura e a sombra de contato. A borda vem opaca, já
        // misturada à tela (o ShadowedRectangle a pinta sobre a sombra, e
        // translúcida ela deixaria o fundo vazar).
        Kirigami.ShadowedRectangle {
            id: glass
            anchors.fill: parent
            radius: s.px(8)
            color: s.glassColor
            border.width: 1
            border.color: Styles.mix(s.screen, s.lineColor, s.dark ? 0.35 : 0.42)
            shadow.size: s.px(Tokens.shadowSize(s.dark, "contact"))
            shadow.yOffset: s.px(Tokens.shadowY(s.dark, "contact"))
            shadow.color: Tokens.shadowColor(s.dark, "contact")
            Behavior on border.color { ColorAnimation { duration: s.motion.fade } }
        }

        // LCD: o cristal fica um pouco para dentro da moldura, e a moldura
        // faz uma sombra interna curta no alto (luz de cima). A forma é a do
        // vidro inteira, um pixel para dentro, e quem para é o gradiente.
        Shape {
            anchors.fill: parent
            visible: !s.dark
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 1
                    x2: 0
                    y2: s.px(7)
                    GradientStop { position: 0; color: Qt.rgba(0.106, 0.200, 0.122, 0.13) }
                    GradientStop { position: 1; color: Qt.rgba(0.106, 0.200, 0.122, 0) }
                }
                PathRectangle {
                    x: 1
                    y: 1
                    width: body.width - 2
                    height: body.height - 2
                    radius: glass.radius - 1
                }
            }
        }

        // Clarão no centro do tubo: o meio do CRT é mais aceso que os cantos.
        Shape {
            id: bloom
            readonly property real d: s.px(100)
            visible: s.glows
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
                xScale: (body.width - s.px(4)) / bloom.d
                yScale: (body.height - s.px(4)) / bloom.d
            }
        }

        // Linhas de varredura (no LCD, as fileiras de pixels do cristal): um
        // fio de 1 px físico a cada 3 px, 6 % de alfa (4 % no LCD, onde a
        // tinta é escura e pesa mais). Perto dos cantos o traço encolhe para
        // acompanhar o arredondado (um clip seria retangular e o traço
        // sairia pelo canto); as pontas caem em pixel inteiro.
        Repeater {
            id: scan
            readonly property int pitch: Math.max(2, s.px(3))
            // Antes do layout a altura é 0: o modelo não pode ficar negativo.
            model: Math.max(0, Math.floor((body.height - 4) / pitch))
            Rectangle {
                required property int index
                readonly property real cy: 2.5 + index * scan.pitch
                readonly property real edge: Math.min(cy, body.height - cy)
                readonly property real r: glass.radius
                readonly property real inset: Math.round(edge >= r ? 1.5 : 1.5 + r - Math.sqrt(r * r - (r - edge) * (r - edge)))
                x: inset
                y: cy - 0.5
                width: body.width - 2 * inset
                height: 1
                color: Qt.alpha(s.lineColor, s.dark ? 0.06 : 0.04)
            }
        }

        // ---- A linha do console ---------------------------------------------
        Row {
            id: line
            x: s.px(16)
            anchors.verticalCenter: parent.verticalCenter
            spacing: s.px(8)

            readonly property real room: body.width - s.px(32)

            // Ponto do REC (pisca em passos) ou o caractere que gira.
            Phosphor {
                id: lead
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                pixelSize: s.px(13)
                glowAlpha: s.glows ? 0.16 : 0
                bold: true
                color: s.lineColor
                opacity: s.recording && !s.blinkOn ? 0.25 : 1
                text: s.recording ? "●" : (s.working ? s.spin : "")
            }
            Phosphor {
                id: tag
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                pixelSize: s.px(13)
                glowAlpha: s.glows ? 0.16 : 0
                bold: true
                color: s.lineColor
                text: s.preparing ? "INIT" : s.recording ? "REC" : s.success ? "[ OK ]"
                      : s.error ? "[ERRO]" : s.notice ? "[AVISO]" : ""
            }
            Phosphor {
                id: msg
                anchors.verticalCenter: parent.verticalCenter
                family: s.monoFamily
                pixelSize: s.px(13)
                glowAlpha: s.glows ? 0.16 : 0
                // Erro e aviso nos tons de texto da janela (no escuro, os
                // claros: #ffb4b4 e #ffe2a6 leem a 10:1 no CRT). No LCD, o
                // vermelho e o âmbar da janela ficavam a 4,4 e 4,5:1 na
                // fileira da linha do cristal: escurecem só o necessário.
                color: s.error ? s.atLeast(Tokens.inkError(s.dark), s.worstScreen, 4.5)
                               : (s.notice ? s.atLeast(Tokens.inkNotice(s.dark), s.worstScreen, 4.5) : s.phosphor)
                text: s.preparing ? "mic " + s.spin
                      : s.recording ? s.clock(s.seconds)
                      : s.working ? s.workName + s.dots
                      : s.label
                // O que sobra da linha depois das outras peças: mensagem
                // longa elide, nunca estica o terminal.
                maxWidth: Math.max(s.px(40), line.room - (lead.visible ? lead.width + line.spacing : 0)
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
                spacing: s.px(2)
                readonly property int cells: 16
                /// Altura par: as células se alinham pela base, e o medidor
                /// fica centrado na linha do texto.
                readonly property int cellHeight: s.even(18)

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

                        /// A altura acesa, em pixels inteiros (eram degraus de
                        /// 2,25 px, que caíam entre pixels).
                        readonly property int lit: Math.round(cell.steps * meter.cellHeight / 8)

                        width: s.px(6)
                        height: meter.cellHeight

                        // Trilho apagado: no LCD, o segmento que não acendeu.
                        Rectangle {
                            anchors.fill: parent
                            color: Qt.alpha(s.lineColor, 0.10)
                        }
                        // Halo da célula acesa (fósforo; o LCD não brilha).
                        Rectangle {
                            visible: s.glows
                            x: -s.px(1)
                            width: parent.width + 2 * s.px(1)
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: -s.px(1)
                            height: cell.lit + 2 * s.px(1)
                            color: Qt.alpha(s.lineColor, 0.16)
                        }
                        Rectangle {
                            width: parent.width
                            anchors.bottom: parent.bottom
                            height: cell.lit
                            color: s.lineColor
                        }
                    }
                }
            }

            // Cursor de bloco: pisca em passos só animando; parado, aceso.
            Rectangle {
                id: cursor
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: s.px(1)
                width: s.px(8)
                height: s.px(15)
                color: s.lineColor
                opacity: s.blinkOn ? 0.9 : 0
                Rectangle {
                    visible: s.glows
                    anchors.fill: parent
                    anchors.margins: -s.px(1)
                    z: -1
                    color: Qt.alpha(s.lineColor, 0.18)
                }
            }
        }
    }
}
