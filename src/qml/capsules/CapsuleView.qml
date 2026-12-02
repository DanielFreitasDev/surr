import QtQuick
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * A cápsula inteira, pronta para qualquer lugar: a janela do daemon
 * (Overlay.qml) e a prévia da página Cápsula das Configurações usam este
 * mesmo item. O que se vê nas Configurações é o que aparece na tela.
 *
 * Aqui o estado do C++ (inteiro) vira fase, texto e cor, e o estilo escolhido
 * só desenha (contrato em CapsuleStyle.qml). Os estados vêm como inteiro
 * porque a janela é criada em C++, sem contexto de propriedades — a interface
 * entre as duas camadas fica mínima.
 */
Item {
    id: root

    // 0 Hidden · 1 Preparing · 2 Recording · 3 Transcribing · 4 Success · 5 Error · 6 LoadingModel · 7 Refining · 8 Notice
    property int state: 0
    property real level: 0.0
    property real seconds: 0.0
    property string message: ""

    // ---- Aparência: as chaves Capsule/* do surrrc --------------------------
    property string styleId: "classica"
    /// "" = a cor do estilo; "system" = a de destaque do Plasma; "#rrggbb".
    property string colorChoice: ""
    /// A cor de destaque do Plasma (o C++ ou a página informam).
    property color systemAccent: "#3daee9"
    /// "small" | "medium" | "large"
    property string sizeId: "medium"
    /// "bottom" | "top": de que borda da tela a cápsula fica perto.
    property string placement: "bottom"
    /// Animações contínuas (a galeria desliga nas miniaturas paradas).
    property bool live: true
    /// "auto" | "light" | "dark": a chave Capsule/theme.
    property string themeChoice: "auto"
    /// O tema do sistema é escuro? O C++ relê a cada gravação (como a cor de
    /// destaque); a página Cápsula informa o da janela, que é o mesmo.
    property bool systemDark: true

    readonly property var styleInfo: Styles.find(styleId)
    readonly property real sizeScale: Styles.sizeScale(sizeId)
    /// A escala do desenho: a do tamanho. A galeria e o palco passam a
    /// deles, e o estilo desenha nela em pixels inteiros (nada de `scale`).
    property real unit: sizeScale
    readonly property bool atTop: placement === "top"
    /// O tema da cápsula, resolvido.
    readonly property bool dark: Tokens.isDark(themeChoice, systemDark)
    /// O tamanho da janela da cápsula; o C++ lê daqui.
    readonly property int canvasWidth: Math.ceil(Styles.canvas.width * unit)
    readonly property int canvasHeight: Math.ceil(Styles.canvas.height * unit)
    /// Da cápsula até a borda da janela do lado da tela; o C++ desconta isto
    /// da margem para a cápsula ficar sempre à mesma distância da borda.
    readonly property int edgeInset: Math.round(Styles.canvas.pad * unit)
    /// A cor escolhida (a do estilo, a do Plasma ou "#rrggbb"), crua.
    readonly property color accent: Styles.accentFor(styleId, colorChoice, systemAccent)
    /// A mesma cor no tema da cápsula (mesmo matiz, luminosidade que lê
    /// sobre o corpo): é com esta que o estilo desenha.
    readonly property color styleAccent: Tokens.adapt(accent, dark)
    /// O item do estilo carregado (os testes e a galeria leem o tamanho dele).
    readonly property Item styleItem: loader.item as Item

    readonly property string phase: {
        if (state === 0) return "hidden"
        if (state === 1) return "preparing"
        if (state === 2) return "recording"
        if (state === 3 || state === 6 || state === 7) return "working"
        if (state === 4) return "success"
        if (state === 5) return "error"
        if (state === 8) return "notice"
        // Um valor que o QML ainda não conhece: escondida, nunca um desenho
        // pela metade.
        return "hidden"
    }
    readonly property string work: {
        if (state === 6) return "loading"
        if (state === 7) return "refining"
        if (state === 3) return "transcribing"
        return ""
    }
    readonly property string label: {
        if (state === 1) return "Preparando…"
        if (state === 2) return seconds.toFixed(1) + " s"
        if (state === 3) return "Transcrevendo…"
        if (state === 4) return message !== "" ? message : "Pronto"
        if (state === 5) return message
        if (state === 6) return "Carregando modelo…"
        if (state === 7) return "Refinando…"
        if (state === 8) return message
        return ""
    }
    // Os tons de estado da janela, no tema da cápsula; gravando, a cor dela.
    readonly property color tone: Tokens.tone(state, dark, styleAccent)

    implicitWidth: canvasWidth
    implicitHeight: canvasHeight

    Loader {
        id: loader
        /// O estilo desenha na escala certa sozinho (todo estilo convertido).
        readonly property bool scalesItself: item ? (item as CapsuleStyle).scalesItself : true
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.atTop ? root.edgeInset : root.height - height - root.edgeInset
        // Estilo ainda não convertido: ampliado como antes, a partir da
        // borda de referência (a da tela, embaixo ou em cima).
        scale: scalesItself ? 1 : root.unit
        transformOrigin: root.atTop ? Item.Top : Item.Bottom
        source: Qt.resolvedUrl(root.styleInfo.file)

        onLoaded: {
            const s = item as CapsuleStyle
            if (!s) {
                console.warn("o estilo da cápsula não herda de CapsuleStyle:", source)
                return
            }
            s.phase = Qt.binding(() => root.phase)
            s.work = Qt.binding(() => root.work)
            s.label = Qt.binding(() => root.label)
            s.level = Qt.binding(() => root.level)
            s.seconds = Qt.binding(() => root.seconds)
            s.accent = Qt.binding(() => root.styleAccent)
            s.tone = Qt.binding(() => root.tone)
            s.live = Qt.binding(() => root.live)
            s.dark = Qt.binding(() => root.dark)
            s.unit = Qt.binding(() => root.unit)
        }
    }
}
