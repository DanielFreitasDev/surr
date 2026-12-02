/*
 * Laboratório de estados dos componentes da janela de Configurações.
 *
 * Renderiza cada componente de src/qml/components, sobre um cartão da janela,
 * em cada estado que ele tem: repouso, hover, pressionado, foco por teclado,
 * desligado, selecionado e aberto (lista, diálogo, aviso). Nos dois temas.
 * Lê o QML direto do fonte, sem compilar nada.
 *
 *   cd <pasta-de-saída>
 *   QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner \
 *       -input <repo>/tools/design/tst_componentes_lab.qml [Componentes::test_estado:<id>]
 *
 * Os arquivos saem na pasta atual: <componente>-<estado>-tema-<claro|escuro>.png.
 * Qualquer aviso do QML reprova. Para os efeitos de GPU, o mesmo comando dentro
 * de xvfb-run … env QT_QPA_PLATFORM=xcb (ver tools/design/README.md).
 */
import QtQuick
import QtQuick.Controls as QQC2
import QtTest
import org.kde.kirigami as Kirigami
import "../../src/qml/components"
import "../../src/qml/components/Brand.js" as Brand
import "captura.js" as Captura

Item {
    id: lab
    width: 640
    height: 300

    property bool dark: false

    Rectangle {
        id: frame
        anchors.fill: parent
        color: Brand.windowBg(lab.dark)

        Card {
            id: card
            anchors.fill: parent
            anchors.margins: 24
            dark: lab.dark
        }
        Item {
            id: slot
            anchors.fill: card
            anchors.margins: 24
        }
    }

    // ---- Espécimes ----------------------------------------------------------
    Component { id: cPrimary; ActionButton { tone: "primary"; text: "Salvar"; icon.name: "document-save-symbolic" } }
    Component { id: cSecondary; ActionButton { tone: "secondary"; text: "Testar a conexão"; icon.name: "network-connect-symbolic" } }
    Component { id: cGhost; ActionButton { tone: "ghost"; text: "Copiar"; icon.name: "edit-copy-symbolic" } }
    Component { id: cDanger; ActionButton { tone: "danger"; text: "Apagar"; icon.name: "edit-delete-symbolic" } }
    Component { id: cDangerQuiet; ActionButton { tone: "dangerQuiet"; text: "Apagar"; icon.name: "edit-delete-symbolic" } }
    Component { id: cIcon; IconButton { icon.name: "weather-clear-symbolic"; tip: "Ver sobre papel de parede claro" } }
    Component { id: cWinClose; WindowButton { kind: "close"; tip: "Fechar" } }
    Component { id: cWinMin; WindowButton { kind: "minimize"; tip: "Minimizar" } }
    Component { id: cWinMax; WindowButton { kind: "maximize"; tip: "Maximizar" } }
    Component {
        id: cChoice
        ChoiceCard {
            width: 300
            text: "Groq"
            description: "Na nuvem: rápido e gratuito, com uma chave de API."
            iconName: "cloud-upload-symbolic"
            hue: Brand.hue(0)
        }
    }
    Component { id: cSwatch; ColorSwatch { swatch: "#7c5cff"; kind: "color" } }
    Component { id: cSwatchAuto; ColorSwatch { swatch: "#e05252"; kind: "auto" } }
    Component { id: cSwatchSystem; ColorSwatch { swatch: "#3daee9"; kind: "system" } }
    Component { id: cSwatchCustom; ColorSwatch { swatch: "#ff9f43"; kind: "custom" } }
    Component {
        id: cSegmented
        Segmented {
            width: 320
            options: [{ value: "small", label: "Pequena" }, { value: "medium", label: "Média" },
                      { value: "large", label: "Grande" }]
            value: "medium"
        }
    }
    Component { id: cSelect; Select { width: 280; model: ["Groq", "Servidor Whisper próprio", "Local"] } }
    Component { id: cField; Field { width: 320; placeholderText: "Endereço do servidor" } }
    Component { id: cPassword; PasswordField { width: 320; text: "segredo-de-exemplo" } }
    Component { id: cSearch; SearchBox { width: 320; placeholderText: "Buscar no que foi ditado" } }
    Component {
        id: cSwitch
        SwitchRow {
            width: 520
            text: "Colar sozinho"
            description: "Cola o texto onde o cursor estava, assim que a transcrição chega."
            iconName: "edit-paste-symbolic"
            tint: Brand.hue(9)[0]
        }
    }
    Component { id: cSlider; SliderControl { width: 300; from: 0; to: 100; value: 40 } }
    Component { id: cStepper; Stepper { from: 0; to: 60; value: 30; unit: "s"; accessibleName: "Tempo" } }
    Component { id: cChipAccent; Chip { text: "Ativo"; tone: "accent"; dot: true } }
    Component { id: cChipSuccess; Chip { text: "Pronto"; tone: "success"; iconName: "checkmark-symbolic" } }
    Component { id: cChipWarning; Chip { text: "sem fala"; tone: "warning" } }
    Component { id: cChipDanger; Chip { text: "falhou"; tone: "danger" } }
    Component { id: cBannerAccent; Banner { width: 520; tone: "accent"; text: "O modelo local roda neste computador, sem internet."; iconName: "documentinfo-symbolic" } }
    Component { id: cBannerDanger; Banner { width: 520; tone: "danger"; text: "A Groq recusou a chave de API."; iconName: "dialog-error-symbolic" } }
    Component { id: cBannerGhost; Banner { width: 520; tone: "ghost"; text: "Nada a aplicar."; iconName: "dialog-information-symbolic" } }
    Component { id: cToast; Toast { maximumWidth: 520 } }
    Component {
        id: cDialog
        ConfirmDialog {
            title: "Apagar todo o histórico?"
            message: "Os textos e as gravações somem deste computador. Não há como desfazer."
            iconName: "edit-delete-symbolic"
            confirmText: "Apagar tudo"
            confirmTone: "danger"
        }
    }
    Component {
        id: cDialogFill
        // O de verdade do Histórico: o tom padrão, o vermelho cheio.
        ConfirmDialog {
            title: "Apagar este registro?"
            message: "O texto e a gravação saem do disco. Não dá para desfazer."
        }
    }
    Component { id: cPicker; ColorPicker { value: "#7c5cff" } }
    Component { id: cKeys; KeyCombo { shortcut: "Ctrl+Alt+Space" } }
    Component { id: cKeycap; Keycap { text: "Pause" } }
    Component { id: cProgress; ProgressLine { width: 320; value: 0.4 } }
    Component { id: cProgressBusy; ProgressLine { width: 320; indeterminate: true } }
    Component { id: cSpinner; Spinner { running: false } }
    Component { id: cWave; Waveform { running: false } }
    Component {
        id: cActionRow
        ActionRow {
            width: 520
            text: "Abrir a pasta das gravações"
            description: "Os arquivos ficam só neste computador."
            iconName: "folder-open-symbolic"
            tint: Brand.hue(6)[0]
            showChevron: true
        }
    }
    Component {
        id: cEmpty
        EmptyState {
            width: 520
            title: "Nada ditado ainda"
            explanation: "Segure a tecla, fale e solte: o texto aparece aqui."
            iconName: "view-history"
            hue: Brand.hue(6)
        }
    }
    Component { id: cSection; SectionTitle { width: 520; title: "Estilo" } }
    Component {
        id: cScroll
        ScrollBarThin { height: 200; orientation: Qt.Vertical; size: 0.3; position: 0.2; active: true; policy: QQC2.ScrollBar.AlwaysOn }
    }

    // ---- Estados --------------------------------------------------------------
    TestCase {
        id: test
        name: "Componentes"
        when: windowShown

        // estados: r repouso, h hover, p pressionado, f foco, d desligado,
        // s selecionado, a aberto; "sel" diz qual propriedade liga o
        // selecionado; "abre" abre o que se abre.
        readonly property var specimens: [
            { id: "botao-primario", c: cPrimary, st: "rhpfd" },
            { id: "botao-secundario", c: cSecondary, st: "rhpfd" },
            { id: "botao-fantasma", c: cGhost, st: "rhpfd" },
            { id: "botao-perigo", c: cDanger, st: "rhpfd" },
            { id: "botao-perigo-discreto", c: cDangerQuiet, st: "rhpfd" },
            { id: "botao-icone", c: cIcon, st: "rhpfds", sel: "active" },
            { id: "janela-fechar", c: cWinClose, st: "rhpf" },
            { id: "janela-minimizar", c: cWinMin, st: "rhpf" },
            { id: "janela-maximizar", c: cWinMax, st: "rhpf" },
            { id: "escolha", c: cChoice, st: "rhpfds", sel: "selected" },
            { id: "cor", c: cSwatch, st: "rhfs", sel: "selected" },
            { id: "cor-automatica", c: cSwatchAuto, st: "rhfs", sel: "selected" },
            { id: "cor-do-sistema", c: cSwatchSystem, st: "rhfs", sel: "selected" },
            { id: "cor-propria", c: cSwatchCustom, st: "rhfs", sel: "selected" },
            { id: "segmentado", c: cSegmented, st: "rhfd" },
            { id: "lista", c: cSelect, st: "rhfda" },
            { id: "campo", c: cField, st: "rhfd" },
            { id: "senha", c: cPassword, st: "rfds", sel: "revealed" },
            { id: "busca", c: cSearch, st: "rhf" },
            { id: "interruptor", c: cSwitch, st: "rhpfds", sel: "checked" },
            { id: "deslizante", c: cSlider, st: "rhpfd" },
            { id: "passo", c: cStepper, st: "rfd" },
            { id: "chip-acento", c: cChipAccent, st: "r" },
            { id: "chip-sucesso", c: cChipSuccess, st: "r" },
            { id: "chip-alerta", c: cChipWarning, st: "r" },
            { id: "chip-perigo", c: cChipDanger, st: "r" },
            { id: "faixa-acento", c: cBannerAccent, st: "r" },
            { id: "faixa-perigo", c: cBannerDanger, st: "r" },
            { id: "faixa-neutra", c: cBannerGhost, st: "r" },
            { id: "aviso", c: cToast, st: "a" },
            { id: "dialogo", c: cDialog, st: "a" },
            { id: "dialogo-apagar", c: cDialogFill, st: "a" },
            { id: "seletor-de-cor", c: cPicker, st: "r" },
            { id: "atalho", c: cKeys, st: "r" },
            { id: "tecla", c: cKeycap, st: "r" },
            { id: "progresso", c: cProgress, st: "rd" },
            { id: "progresso-indeterminado", c: cProgressBusy, st: "r" },
            { id: "carregando", c: cSpinner, st: "r" },
            { id: "onda", c: cWave, st: "r", semTema: true },
            { id: "linha-de-acao", c: cActionRow, st: "rhpfd" },
            { id: "vazio", c: cEmpty, st: "r" },
            { id: "titulo-de-secao", c: cSection, st: "r" },
            { id: "rolagem", c: cScroll, st: "rhp" }
        ]
        readonly property var names: ({ r: "repouso", h: "hover", p: "pressionado", f: "foco",
                                        d: "desligado", s: "selecionado", a: "aberto" })

        function init() {
            failOnWarning(/./)
        }

        function test_estado_data() {
            return specimens.map(s => ({ tag: s.id, spec: s }))
        }

        function place(obj) {
            obj.x = Math.round((slot.width - obj.width) / 2)
            obj.y = Math.round((slot.height - obj.height) / 2)
        }

        // A opção marcada do Segmented (o botão que recebe o Tab).
        function markedOption(seg) {
            for (const child of seg.children) {
                for (const option of child.children) {
                    if (option.selected === true) {
                        return option
                    }
                }
            }
            return null
        }

        function enterState(obj, spec, code) {
            // No segmentado, o meio é a opção marcada, que não ganha fundo de
            // hover (de propósito); o hover vai na primeira, que não está
            // marcada. E o foco do Tab é do botão da opção marcada, não da
            // raiz: forçar o foco na raiz não acende o anel de nada.
            const segmented = spec.id === "segmentado"
            const cx = segmented && code === "h" ? obj.width / 6 : obj.width / 2
            const cy = obj.height / 2
            if (code === "h") {
                mouseMove(obj, cx, cy)
            } else if (code === "p") {
                mouseMove(obj, cx, cy)
                mousePress(obj, cx, cy)
            } else if (code === "f") {
                (segmented ? markedOption(obj) : obj).forceActiveFocus(Qt.TabFocusReason)
            } else if (code === "d") {
                obj.enabled = false
            } else if (code === "s") {
                obj[spec.sel] = true
            } else if (code === "a") {
                if (spec.id === "aviso") {
                    obj.text = "Configurações salvas"
                } else if (spec.id === "lista") {
                    obj.popup.open()
                } else {
                    obj.open()
                }
            }
        }

        function leaveState(obj, code) {
            if (code === "p") {
                mouseRelease(obj, obj.width / 2, obj.height / 2)
            }
            mouseMove(lab, 1, 1)
        }

        function test_estado(row) {
            const spec = row.spec
            for (const dark of [false, true]) {
                lab.dark = dark
                for (const code of spec.st.split("")) {
                    // A Waveform não tem tema: as cores são as do banner nos dois.
                    const obj = createTemporaryObject(spec.c, slot, spec.semTema ? {} : { dark: dark })
                    verify(obj, spec.id + " carregou")
                    place(obj)
                    wait(50)
                    enterState(obj, spec, code)
                    // Diálogo e lista: a foto só depois de a entrada terminar
                    // (opened). No Xvfb, os 400 ms fixos às vezes pegavam o
                    // diálogo ainda crescendo e meio transparente, e duas fotos
                    // da mesma versão diferiam em 67 % dos pixels.
                    const popup = code === "a" ? (spec.id === "lista" ? obj.popup : (obj.opened !== undefined ? obj : null)) : null
                    if (popup) {
                        tryCompare(popup, "opened", true, 5000)
                    }
                    // Os Behaviors de cor e de sombra (e o escurecido do fundo)
                    // levam até ~250 ms.
                    wait(400)
                    const target = lab.Window.contentItem ? lab.Window.contentItem : lab
                    Captura.whole(test, target, pixelFrame, Screen.devicePixelRatio).save(spec.id + "-" + names[code] + "-tema-" + (dark ? "escuro" : "claro") + ".png")
                    leaveState(obj, code)
                    obj.destroy()
                    wait(30)
                }
            }
            lab.dark = false
        }
    }

    // A moldura da foto inteira (captura.js): vazia, não desenha nada.
    Item { id: pixelFrame }
}
