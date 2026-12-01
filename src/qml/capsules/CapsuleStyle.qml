import QtQuick

/*
 * O contrato de um estilo da cápsula. Cada estilo (Capsule*.qml) herda daqui
 * e só desenha: o CapsuleView.qml traduz o estado do C++ em fase e texto,
 * resolve a cor, escolhe o tamanho e posiciona o estilo na janela.
 *
 * Regras de todo estilo:
 *  - Lê `phase` (e os atalhos abaixo), nunca o inteiro do estado: só o
 *    CapsuleView conhece os números (check qml-enum).
 *  - Define implicitWidth/implicitHeight: o tamanho da cápsula na escala 1.
 *    Cabe em 512 × 96: a janela (560 × 144) menos a folga de 24 px de cada
 *    lado. Sombra e brilho podem passar da cápsula, mas têm de se apagar
 *    dentro da folga: o que chega à borda da janela vira um corte reto.
 *  - Anima a entrada e a saída por `shown` (a janela some logo depois do
 *    "hidden" no daemon, mas a prévia das Configurações mostra a saída).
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
    /// A cor da cápsula: a escolhida pelo usuário, ou a do estilo.
    property color accent: "#e05252"
    /// A cor do estado: gravando é `accent`; trabalhando, azul (refinando,
    /// violeta); pronto, verde; erro, vermelho; aviso, âmbar.
    property color tone: accent
    /// Animações contínuas permitidas (a galeria desliga nas miniaturas).
    property bool live: true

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
