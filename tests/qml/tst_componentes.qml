/*
 * Os controles próprios da janela (src/qml/components) fazem o que os do
 * Kirigami/FormCard faziam, e mais:
 *   - a linha inteira liga e desliga o interruptor (clique e Espaço);
 *   - o segmentado devolve o valor da opção clicada;
 *   - o filete aparece só entre linhas visíveis, e acompanha quem some;
 *   - a roda do mouse não troca combo nem número: rola a página (o combo
 *     antigo engolia a roda, e a página parava);
 *   - o número só avisa mudança feita pelo usuário, e o digitado sem Enter
 *     vale ao sair do campo;
 *   - o combo anda pelas setas, e o segmentado também;
 *   - o atalho "Ctrl++" vira as teclas Ctrl e "+";
 *   - no diálogo, Enter confirma a ação comum e cancela a destrutiva;
 *   - a barra de rolagem da página não rouba largura do conteúdo (senão o
 *     texto que quebra diferente faz a barra aparecer e sumir sem fim, e a
 *     janela trava — visto no contêiner do CI).
 *   - o brilho que segue o mouse chega até a borda do cartão e respeita o
 *     canto arredondado (antes, um recorte reto aparecia como um quadrado).
 *   - a pílula que liga e desliga engrossa o texto sem mudar de largura
 *     (antes, marcar um chip de fase o alargava e empurrava os vizinhos).
 *   - o apagar de cada item de uma lista (dangerQuiet) tem o texto dos
 *     vizinhos e a lixeira vermelha, e fica todo vermelho com o foco.
 *   - o ícone de linha lê sobre o quadradinho tingido, com a cor de toda
 *     página e de todo estado, nos dois temas (3:1 no claro, 4,5:1 no
 *     escuro; antes, o violeta ficava a 2,46:1 no escuro).
 * Cada caso fica vermelho se o comportamento correspondente sumir.
 */
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtTest
import org.kde.kirigami as Kirigami
import "../../src/qml/components"
import "../../src/qml/components/Brand.js" as Brand
import "../../src/qml/capsules/CapsuleTokens.js" as CapsuleTokens
import "../../src/qml/pages"

Item {
    width: 640
    height: 480

    QQC2.ScrollView {
        id: sv
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: sv.availableWidth
            spacing: 8

            Card {
                SettingRow { id: rowA; title: "A"; visible: false }
                SettingRow { id: rowB; title: "B" }
                SwitchRow { id: sw; text: "Ligar"; description: "Uma descrição." }
            }
            Segmented {
                id: seg
                property var last: null
                options: [
                    { value: "a", label: "Um" },
                    { value: "b", label: "Dois" },
                    { value: "c", label: "Três" }
                ]
                value: "a"
                onActivated: (value) => last = value
            }
            Select {
                id: combo
                model: ["x", "y", "z"]
            }
            Stepper {
                id: stepper
                property int modified: 0
                from: 0
                to: 100
                stepSize: 10
                value: 50
                onValueModified: modified++
            }
            Field { id: otherField }
            KeyCombo { id: keys }
            ToggleLabel { id: pillLabel; text: "Transcrevendo" }
            QQC2.Label { id: pillRegular; text: "Transcrevendo" }
            ActionButton { id: quietDelete; tone: "dangerQuiet"; text: "Apagar"; icon.name: "edit-delete-symbolic" }
            RowText { id: rowIcon; title: "Linha"; iconName: "configure-symbolic" }
            Item { Layout.preferredHeight: 1600 }
        }
    }

    // Uma página que transborda: a barra de rolagem aparece.
    Item {
        x: 700
        width: 360
        height: 240
        SurrPage {
            id: longPage
            anchors.fill: parent
            title: "Página longa"
            Repeater {
                model: 30
                delegate: HelpText {
                    required property int index
                    text: "Linha " + index + " de um texto que quebra conforme a largura disponível da coluna."
                }
            }
        }
    }

    ConfirmDialog {
        id: plainDialog
        property int accepts: 0
        property int rejects: 0
        title: "Retranscrever?"
        confirmText: "Retranscrever"
        confirmTone: "primary"
        onAccepted: accepts++
        onRejected: rejects++
    }
    ConfirmDialog {
        id: dangerDialog
        property int accepts: 0
        property int rejects: 0
        title: "Apagar?"
        onAccepted: accepts++
        onRejected: rejects++
    }
    // Só para medir: o teste dos recuos não mexe nos contadores dos outros.
    ConfirmDialog {
        id: layoutDialog
        title: "Apagar este registro?"
        message: "O texto e a gravação saem do disco. Não dá para desfazer."
    }

    // O brilho que segue o mouse, sobre um fundo preto opaco, dentro da
    // janela do teste (o instantâneo recorta a janela).
    Rectangle {
        id: spotBox
        x: 420
        y: 360
        width: 200
        height: 100
        color: "black"
        Spotlight {
            id: spotItem
            anchors.fill: parent
            radius: 14
            edge: 1.5
            tint: "#ffffff"
            strength: 0.6
            edgeStrength: 1
            pointX: 100
            pointY: 0
            active: true
        }
    }

    TestCase {
        name: "Componentes"
        when: windowShown

        function divider(row) {
            return findChild(row, "rowDivider")
        }

        // Cada caso começa do mesmo lugar: uma falha não contamina a seguinte.
        function init() {
            rowA.visible = false
            sw.checked = false
            seg.last = null
            combo.currentIndex = 0
            stepper.value = 50
            stepper.modified = 0
            sv.contentItem.contentY = 0
            wait(50)
        }

        function test_fileteSoEntreLinhasVisiveis() {
            verify(!divider(rowB).visible, "B é a primeira visível: sem filete")
            verify(divider(sw).visible, "o interruptor vem depois de B: com filete")
            rowA.visible = true
            wait(50)
            verify(!divider(rowA).visible, "A voltou a ser a primeira")
            verify(divider(rowB).visible, "B ganhou o filete")
        }

        function test_linhaInteiraLigaOInterruptor() {
            // Clique no texto, longe do desenho do interruptor.
            mouseClick(sw, 30, sw.height / 2)
            verify(sw.checked, "clique no título ligou")
            sw.forceActiveFocus()
            keyClick(Qt.Key_Space)
            verify(!sw.checked, "Espaço desligou")
        }

        function test_segmentadoDevolveOValor() {
            mouseClick(seg, seg.width * 5 / 6, seg.height / 2)
            compare(seg.last, "c")
            mouseClick(seg, seg.width / 2, seg.height / 2)
            compare(seg.last, "b")
        }

        function test_rodaRolaAPaginaENaoMudaValores() {
            const flick = sv.contentItem
            mouseWheel(combo, 10, combo.height / 2, 0, -120)
            mouseWheel(stepper, 10, stepper.height / 2, 0, -120)
            wait(400)
            compare(combo.currentIndex, 0, "a roda não trocou o combo")
            compare(stepper.value, 50, "a roda não mexeu no número")
            compare(stepper.modified, 0)
            verify(flick.contentY > 0, "a página rolou: " + flick.contentY)
        }

        function test_quebraSemPalavraSozinha() {
            // A última palavra vai junto da penúltima, e a palavra de uma
            // letra junto da seguinte: só espaços viram inseparáveis.
            const nb = " "
            compare(Brand.typeset("Escolha o estilo, a cor, o tema, o tamanho e o lugar."),
                    "Escolha o" + nb + "estilo, a" + nb + "cor, o" + nb + "tema, o" + nb + "tamanho e" + nb + "o" + nb + "lugar.")
            compare(Brand.typeset("Partida"), "Partida")
            compare(Brand.typeset(""), "")
            const frase = "O aviso que aparece na tela enquanto você dita."
            compare(Brand.typeset(frase).replace(/ /g, " "), frase)
        }

        function test_brilhoDoCabecalhoSegueOIcone() {
            // O Settings.qml desenha o brilho atrás da página, fora do recorte
            // dela, no centro do ícone do cabeçalho: a página diz onde ele
            // está, já com a rolagem, e o diâmetro (zero sem ícone).
            compare(longPage.glowSize, 0, "sem ícone, sem brilho")
            longPage.iconName = "input-keyboard-symbolic"
            longPage.flickable.contentY = 0
            waitForRendering(longPage)
            const icone = Math.round(Kirigami.Units.gridUnit * 3)
            fuzzyCompare(longPage.glowSize, icone * 2.4, 0.01)
            fuzzyCompare(longPage.glowCenter.x, Math.round(Kirigami.Units.gridUnit * 1.6) + icone / 2, 1)
            fuzzyCompare(longPage.glowCenter.y, Math.round(Kirigami.Units.gridUnit * 0.5) + icone / 2, 1)
            const parado = longPage.glowCenter.y
            longPage.flickable.contentY = 40
            fuzzyCompare(longPage.glowCenter.y, parado - 40, 0.01)
            longPage.flickable.contentY = 0
            longPage.iconName = ""
            compare(longPage.glowSize, 0)
        }

        function test_numeroSoAvisaMudancaDoUsuario() {
            stepper.value = 30
            compare(stepper.modified, 0, "mudança pelo programa não conta")
            const spin = findChild(stepper, "spin")
            verify(spin !== null)
            mouseClick(spin, spin.width - 8, spin.height / 2)
            compare(stepper.value, 40)
            compare(stepper.modified, 1)
        }

        function test_numeroDigitadoValeAoSairDoCampo() {
            const spin = findChild(stepper, "spin")
            spin.forceActiveFocus()
            spin.contentItem.selectAll()
            keyClick(Qt.Key_7)
            keyClick(Qt.Key_0)
            compare(stepper.modified, 0, "ainda digitando")
            otherField.forceActiveFocus()
            compare(stepper.value, 70)
            compare(stepper.modified, 1, "confirmado ao perder o foco")
        }

        function test_segmentadoAndaPelasSetas() {
            mouseClick(seg, seg.width / 6, seg.height / 2)
            compare(seg.last, "a")
            keyClick(Qt.Key_Right)
            compare(seg.last, "b", "seta para a direita escolhe a próxima")
            seg.value = "b"
            keyClick(Qt.Key_Left)
            compare(seg.last, "a")
        }

        function test_atalhoComMaisVira2Teclas() {
            compare(keys.keys("Ctrl++"), ["Ctrl", "+"])
            compare(keys.keys("Meta+Shift+D"), ["Meta", "Shift", "D"])
            compare(keys.keys("Pause, Meta+D"), ["Pause"])
            compare(keys.keys(""), [])
        }

        function test_enterNoDialogo() {
            plainDialog.open()
            tryCompare(plainDialog, "opened", true)
            keyClick(Qt.Key_Return)
            tryCompare(plainDialog, "visible", false)
            compare(plainDialog.accepts, 1, "Enter confirmou a ação comum")

            dangerDialog.open()
            tryCompare(dangerDialog, "opened", true)
            keyClick(Qt.Key_Return)
            tryCompare(dangerDialog, "visible", false)
            compare(dangerDialog.accepts, 0, "Enter nunca apaga")
            compare(dangerDialog.rejects, 1)
        }

        // O rodapé de um T.Dialog fica colado na borda de baixo. Os botões têm
        // de ficar com o mesmo recuo da direita e de baixo, e o vão até o
        // conteúdo também: antes da 0.6, o botão vermelho encostava na borda
        // (0 px embaixo, 36 px em cima).
        function test_botoesDoDialogoComRecuoIgual() {
            layoutDialog.open()
            tryCompare(layoutDialog, "opened", true)
            const row = layoutDialog.footer.children[0]
            const surface = layoutDialog.background
            const p = row.mapToItem(surface, 0, 0)
            const below = surface.height - (p.y + row.height)
            const right = surface.width - (p.x + row.width)
            const content = layoutDialog.contentItem.mapToItem(surface, 0, 0)
            const gap = p.y - (content.y + layoutDialog.contentItem.height)
            const step = layoutDialog.padding
            // Fecha antes de conferir: aberto, o fundo escurecido estragaria
            // os testes seguintes se este falhasse.
            layoutDialog.close()
            tryCompare(layoutDialog, "visible", false)
            verify(Math.abs(below - step) <= 1, "recuo de baixo " + below + ", o passo é " + step)
            verify(Math.abs(right - step) <= 1, "recuo da direita " + right + ", o passo é " + step)
            verify(Math.abs(gap - step) <= 1, "vão até o conteúdo " + gap + ", o passo é " + step)
        }

        function test_barraDeRolagemNaoRoubaLargura() {
            const flick = longPage.contentItem as Flickable
            tryVerify(() => flick.contentHeight > flick.height, 2000, "a página transborda")
            const bar = longPage.QQC2.ScrollBar.vertical
            verify(bar.visible, "a barra de rolagem aparece")
            compare(longPage.availableWidth, longPage.width, "o conteúdo usa a largura toda")
        }

        function test_comboAndaPelasSetas() {
            combo.forceActiveFocus()
            keyClick(Qt.Key_Down)
            compare(combo.currentIndex, 1)
            keyClick(Qt.Key_Up)
            compare(combo.currentIndex, 0)
        }

        function test_pilulaMarcadaNaoMudaDeLargura() {
            pillLabel.strong = false
            const off = pillLabel.implicitWidth
            pillLabel.strong = true
            compare(pillLabel.implicitWidth, off, "marcar não muda a largura")
            // A reserva é necessária: o negrito é mais largo que o regular.
            verify(pillRegular.implicitWidth < off, "regular " + pillRegular.implicitWidth + " × reservado " + off)
            pillLabel.strong = false
        }

        // Um "Apagar" vermelho em cada cartão do Histórico competia com o
        // texto ditado: em repouso ele tem o texto dos vizinhos, e o
        // vermelho fica na lixeira; acende todo quando a ação está por vir.
        function test_apagarDiscretoAcendeComOFoco() {
            const dark = quietDelete.dark
            verify(Qt.colorEqual(quietDelete.foreground, Brand.text(dark)),
                   "em repouso, o texto dos vizinhos: " + quietDelete.foreground)
            verify(Qt.colorEqual(quietDelete.iconColor, Brand.danger(dark)),
                   "a lixeira segue vermelha: " + quietDelete.iconColor)
            quietDelete.forceActiveFocus(Qt.TabFocusReason)
            verify(quietDelete.visualFocus, "foco pelo teclado")
            verify(Qt.colorEqual(quietDelete.foreground, Brand.danger(dark)),
                   "com o foco, todo vermelho: " + quietDelete.foreground)
            quietDelete.focus = false
            verify(Qt.colorEqual(quietDelete.foreground, Brand.text(dark)), "sem o foco, volta")
        }

        function test_iconeDeLinhaLeSobreOQuadradinho() {
            const tints = Brand.hues.map(pair => pair[1]).concat(Brand.hues.map(pair => pair[0]))
                .concat([Brand.teal, Brand.violet])
            const ratio = c => CapsuleTokens.contrast(CapsuleTokens.luminance(CapsuleTokens.toRgb(c)),
                                                      CapsuleTokens.luminance(CapsuleTokens.toRgb(rowIcon.tile)))
            const failures = []
            for (const dark of [false, true]) {
                rowIcon.dark = dark
                const need = dark ? 4.5 : 3.0
                const states = [Brand.success(dark), Brand.warning(dark), Brand.danger(dark), Brand.accent(dark)]
                for (const tint of tints.concat(states)) {
                    rowIcon.tint = tint
                    const r = ratio(rowIcon.glyph)
                    if (r < need - 0.005) {
                        failures.push((dark ? "escuro " : "claro ") + tint + ": " + r.toFixed(2))
                    }
                }
            }
            verify(failures.length === 0, failures.join("; "))
        }

        // O brilho é desenhado com a forma do cartão. Antes, um recorte reto
        // 6 px para dentro da borda cortava o brilho, e o corte aparecia como
        // um quadrado quando o mouse chegava perto da borda.
        function test_brilhoChegaNaBordaERespeitaOCanto() {
            spotItem.pointX = 100
            spotItem.pointY = 0
            let img = grabImage(spotBox)
            verify(img.pixel(100, 3).r > 0.25, "aceso logo abaixo da borda de cima: " + img.pixel(100, 3).r)
            spotItem.pointX = 2
            spotItem.pointY = 2
            img = grabImage(spotBox)
            compare(img.pixel(1, 1).r, 0, "nada aceso fora do canto arredondado")
            verify(img.pixel(8, 8).r > 0.25, "aceso dentro do canto: " + img.pixel(8, 8).r)
        }
    }
}
