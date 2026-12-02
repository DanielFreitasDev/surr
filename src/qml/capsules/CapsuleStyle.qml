import QtQuick
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * O contrato de um estilo da cápsula. Cada estilo (Capsule*.qml) herda daqui
 * e só desenha: o CapsuleView.qml traduz o estado do C++ em fase e texto,
 * resolve a cor, escolhe o tamanho e posiciona o estilo na janela.
 *
 * Regras de todo estilo:
 *  - Lê `phase` (e os atalhos abaixo), nunca o inteiro do estado: só o
 *    CapsuleView conhece os números (check qml-enum).
 *  - Declara designWidth/designHeight: o tamanho da cápsula na escala 1 (o
 *    implicitWidth/Height sai daí, em `unit`). Cabe em 512 × 96: a janela
 *    (560 × 144) menos a folga de 24 px de cada lado. Sombra e brilho podem passar da cápsula, mas têm de se apagar
 *    dentro da folga: o que chega à borda da janela vira um corte reto.
 *  - Anima a entrada e a saída por `shown` (a janela some logo depois do
 *    "hidden" no daemon, mas a prévia das Configurações mostra a saída),
 *    com as durações de `motion`: a mesma língua de movimento nos dez
 *    estilos, na velocidade de animação do Plasma.
 *  - Animação contínua só com `animating` (`live` e visível): as miniaturas
 *    da galeria ficam paradas, e a cápsula escondida não gasta nada.
 *  - Texto nunca passa por MultiEffect nem por `layer`: com a cápsula
 *    ampliada (tamanho Grande), a textura sai borrada. Sombra e brilho saem
 *    de silhuetas (formas sem texto) ou do Kirigami.ShadowedRectangle.
 *  - Mensagem longa (erro) elide, nunca estica a cápsula para fora da janela.
 *  - Nada recebe foco nem mouse: a janela é transparente a entrada, e o
 *    Ctrl+V da entrega tem de chegar ao aplicativo do usuário.
 *  - Funciona no renderizador por software (o surr-snapshot e o teste do
 *    pacote): lá o MultiEffect não desenha nada, e o estilo tem de continuar
 *    legível sem ele.
 *  - Tem as duas versões, clara e escura (`dark`), desenhadas: nunca a
 *    escura invertida. O comum (estados, corpo sólido, texto, sombra) vem de
 *    CapsuleTokens.js; cor própria do estilo fica em par `s.dark ? a : b`.
 *    Texto ≥ 4,5:1 sobre o corpo e formas de estado ≥ 3:1, nos dois temas,
 *    sobre papel de parede claro e escuro (o corpo é opaco, ou quase).
 *  - Desenha em `unit`: toda medida passa por px(), que devolve pixels
 *    inteiros. O tamanho vem de designWidth × designHeight (na escala 1).
 *    Ampliar o desenho pronto (o `scale` de antes) deixava barras de 3, 2,
 *    2, 2 px e texto borrado fora do tamanho Médio; desenhar em cada tamanho
 *    deixa tudo na grade de pixels.
 */
Item {
    id: style

    /// "hidden" | "preparing" | "recording" | "working" | "success" | "error" | "notice"
    property string phase: "hidden"
    /// O trabalho da fase "working": "transcribing" | "loading" | "refining".
    property string work: ""
    /// O texto pronto ("Preparando…", "3.2 s", "Transcrevendo…", a mensagem).
    property string label: ""
    /// Nível do microfone, de 0 a 1, enquanto grava.
    property real level: 0
    /// Segundos desde o começo da gravação.
    property real seconds: 0
    /// A cor da cápsula: a escolhida pelo usuário, ou a do estilo, já no tema
    /// (mesmo matiz, luminosidade que lê sobre o corpo: Tokens.adapt).
    property color accent: "#e05252"
    /// A cor do estado, com o tom da janela no tema (CapsuleTokens.tone):
    /// gravando e preparando são `accent`; transcrevendo e carregando, o azul
    /// `info`; refinando, o violeta do acento; pronto, turquesa; erro,
    /// vermelho; aviso, âmbar.
    property color tone: accent
    /// Animações contínuas permitidas (a galeria desliga nas miniaturas).
    property bool live: true
    /// O tema da cápsula: escura (true) ou clara. Quem resolve é o
    /// CapsuleView: o tema do sistema, ou o fixado em Capsule/theme.
    property bool dark: true
    /// A escala do desenho: 0,85 (Pequena), 1 (Média), 1,2 (Grande); a
    /// galeria e o palco usam outras.
    property real unit: 1
    /// O tamanho da cápsula na escala 1 (cabe em 512 × 96).
    property int designWidth: 0
    property int designHeight: 0
    /// As durações da tabela de movimento (CapsuleTokens.motion) na
    /// velocidade de animação do Plasma: s.motion.fade, .rise, .pop, .morph,
    /// .level.
    readonly property var motion: Tokens.motionAt(Kirigami.Units.longDuration)

    implicitWidth: px(designWidth)
    implicitHeight: px(designHeight)

    /// Uma medida do desenho (em px da escala 1), na escala de agora, em
    /// pixels inteiros. Uma medida que não é zero nunca some.
    function px(v) {
        const r = Math.round(v * unit)
        return r === 0 && v !== 0 ? Math.sign(v) : r
    }
    /// Altura par (no mínimo 2), em pixels: uma barra centrada numa faixa de
    /// altura par fica simétrica em volta da linha do meio.
    function even(v) {
        return Math.max(2, 2 * Math.round(v * unit / 2))
    }

    readonly property bool shown: phase !== "hidden"
    readonly property bool preparing: phase === "preparing"
    readonly property bool recording: phase === "recording"
    /// Microfone aberto: preparando ou gravando.
    readonly property bool listening: preparing || recording
    readonly property bool working: phase === "working"
    readonly property bool success: phase === "success"
    readonly property bool error: phase === "error"
    readonly property bool notice: phase === "notice"
    readonly property bool animating: live && shown
}
