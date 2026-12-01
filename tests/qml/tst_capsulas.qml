/*
 * A cápsula e os estilos dela (src/qml/capsules):
 *   - todo estilo do catálogo carrega, herda o contrato e passa por todas as
 *     fases sem nenhum aviso do QML, com texto em toda fase visível e
 *     cabendo na janela;
 *   - o estado do C++ vira a fase certa (o mesmo inteiro do enum);
 *   - estilo desconhecido (surrrc editado à mão) vira a Clássica;
 *   - a cor: a do estilo, a do Plasma ("system") ou "#rrggbb"; lixo vira a
 *     do estilo;
 *   - a janela cresce com o tamanho, e a folga cresce junto;
 *   - parada (miniatura da galeria), a cápsula não anima.
 * Cada caso fica vermelho se o comportamento correspondente sumir.
 */
import QtQuick
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles

Item {
    width: 760
    height: 240

    CapsuleView {
        id: capsule
        width: canvasWidth
        height: canvasHeight
        systemAccent: "#3daee9"
    }

    TestCase {
        name: "Capsulas"
        when: windowShown

        // As fases do CapsuleView, pelo inteiro do OverlayController::State.
        readonly property var phases: ["hidden", "preparing", "recording", "working", "success",
                                       "error", "working", "working", "notice"]
        readonly property var messages: ["", "", "", "", "Pronto", "A Groq recusou a chave de API.", "", "",
                                         "Não ouvi fala"]

        function init() {
            failOnWarning(/./)
            capsule.styleId = "classica"
            capsule.colorChoice = ""
            capsule.sizeId = "medium"
            capsule.placement = "bottom"
            capsule.live = true
            capsule.level = 0.6
            capsule.seconds = 2.5
            capsule.message = ""
            capsule.state = 0
        }

        function test_cadaEstiloEmCadaFase_data() {
            return Styles.styles.map(s => ({ tag: s.id, id: s.id, file: s.file }))
        }

        function test_cadaEstiloEmCadaFase(row) {
            capsule.styleId = row.id
            const item = capsule.styleItem
            verify(item, "o estilo carregou")
            verify(String(item).startsWith(row.file.replace(".qml", "")), "carregou " + String(item))
            verify(item.implicitWidth > 0 && item.implicitWidth <= Styles.canvas.width - 2 * Styles.canvas.pad,
                   "largura " + item.implicitWidth)
            verify(item.implicitHeight > 0 && item.implicitHeight <= Styles.canvas.height - 2 * Styles.canvas.pad,
                   "altura " + item.implicitHeight)
            for (let state = 0; state < phases.length; ++state) {
                capsule.message = messages[state]
                capsule.state = state
                compare(item.phase, phases[state], "fase do estado " + state)
                compare(item.shown, state !== 0)
                if (state !== 0) {
                    verify(item.label !== "", "texto no estado " + state)
                }
                wait(30)
            }
            capsule.state = 0
        }

        function test_trabalhoDizQualE() {
            capsule.state = 3
            compare(capsule.work, "transcribing")
            capsule.state = 6
            compare(capsule.work, "loading")
            compare(capsule.label, "Carregando modelo…")
            capsule.state = 7
            compare(capsule.work, "refining")
        }

        function test_estiloDesconhecidoViraClassica() {
            capsule.styleId = "nao-existe"
            compare(capsule.styleInfo.id, "classica")
            verify(String(capsule.styleItem).startsWith("CapsuleClassic"))
        }

        function test_corDaCapsula() {
            capsule.styleId = "aurora"
            compare(capsule.accent, Qt.color(Styles.find("aurora").accent), "a do estilo")
            capsule.colorChoice = "system"
            compare(capsule.accent, Qt.color("#3daee9"), "a do Plasma")
            capsule.colorChoice = "#1FD1C1"
            compare(capsule.accent, Qt.color("#1fd1c1"), "a escolhida")
            capsule.colorChoice = "lixo"
            compare(capsule.accent, Qt.color(Styles.find("aurora").accent), "lixo vira a do estilo")
            // Gravando, a cor do estado é a da cápsula; no erro, a de erro.
            capsule.colorChoice = "#1fd1c1"
            capsule.state = 2
            compare(capsule.tone, Qt.color("#1fd1c1"))
            capsule.state = 5
            compare(capsule.tone, Qt.color("#e05252"))
        }

        function test_janelaCresceComOTamanho() {
            let previous = 0
            for (const size of ["small", "medium", "large"]) {
                capsule.sizeId = size
                verify(capsule.canvasWidth > previous, size)
                previous = capsule.canvasWidth
                compare(capsule.edgeInset, Math.round(Styles.canvas.pad * Styles.sizeScale(size)))
            }
            capsule.sizeId = "gigante"
            compare(capsule.sizeScale, 1.0, "tamanho desconhecido vira o médio")
        }

        function test_paradaNaoAnima() {
            capsule.state = 2
            capsule.live = false
            verify(!capsule.styleItem.animating)
            capsule.live = true
            verify(capsule.styleItem.animating)
            capsule.state = 0
            verify(!capsule.styleItem.animating, "escondida também não")
        }
    }
}
