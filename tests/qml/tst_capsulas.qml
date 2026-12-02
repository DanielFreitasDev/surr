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
 *   - parada (miniatura da galeria), a cápsula não anima;
 *   - o tema: automático segue o sistema, claro e escuro fixam; o estilo
 *     recebe o tema resolvido;
 *   - a cor no tema: mesmo matiz, 3,2:1 sobre o corpo nos dois temas; no
 *     escuro as cores do catálogo saem iguais; o Branco na clara vira grafite;
 *   - os tons de estado são os da janela (Brand.js), nos dois temas.
 * Cada caso fica vermelho se o comportamento correspondente sumir.
 */
import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles
import "../../src/qml/capsules/CapsuleTokens.js" as Tokens
import "../../src/qml/components/Brand.js" as Brand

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
            capsule.themeChoice = "auto"
            capsule.systemDark = true
        }

        // Contraste WCAG calculado aqui, sem usar o código que se testa.
        function lum(c) {
            const f = v => v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
            return 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b)
        }
        function ratio(a, b) {
            const la = lum(Qt.color(a))
            const lb = lum(Qt.color(b))
            return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05)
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
            compare(capsule.tone, Qt.color(Brand.danger(capsule.dark)))
        }

        function test_temaDaCapsula() {
            capsule.state = 2
            capsule.systemDark = false
            verify(!capsule.dark, "automático segue o sistema claro")
            verify(!capsule.styleItem.dark, "o estilo recebe o tema")
            capsule.systemDark = true
            verify(capsule.dark, "automático segue o sistema escuro")
            verify(capsule.styleItem.dark)
            capsule.themeChoice = "light"
            verify(!capsule.dark, "clara fixada, com o sistema escuro")
            capsule.systemDark = false
            capsule.themeChoice = "dark"
            verify(capsule.dark, "escura fixada, com o sistema claro")
            capsule.themeChoice = "lixo"
            verify(!capsule.dark, "valor desconhecido segue o sistema")
        }

        function test_corNoTema_data() {
            const rows = Styles.swatches.map(w => ({ tag: w.name, color: w.color }))
            for (const st of Styles.styles) {
                rows.push({ tag: "estilo " + st.id, color: st.accent })
            }
            rows.push({ tag: "destaque do Plasma", color: "#3daee9" })
            rows.push({ tag: "escura demais", color: "#1d1440" })
            return rows
        }

        function test_corNoTema(row) {
            capsule.colorChoice = row.color
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                const shown = capsule.styleAccent
                const r = ratio(shown, Tokens.body(dark))
                verify(r >= 3.2 - 0.01, (dark ? "escura" : "clara") + ": " + shown + " a " + r.toFixed(2) + ":1")
                const before = Tokens.rgbToOklch(Tokens.toRgb(row.color))
                const after = Tokens.rgbToOklch(Tokens.toRgb(String(shown)))
                if (before[1] >= 0.03) {
                    let dh = Math.abs(before[2] - after[2]) * 180 / Math.PI
                    dh = Math.min(dh, 360 - dh)
                    verify(dh < 4, "o matiz fica: girou " + dh.toFixed(1) + "°")
                }
                // A escura parte da cápsula de hoje: a cor que já lia fica igual.
                if (dark && ratio(row.color, Tokens.body(true)) >= 3.2) {
                    compare(String(shown), row.color, "no escuro, a cor de sempre")
                }
            }
            capsule.colorChoice = "#f2f2f4"
            capsule.themeChoice = "light"
            compare(String(capsule.styleAccent), "#3d3a4f", "o Branco na clara vira grafite")
        }

        // Estilo convertido desenha em pixels inteiros em qualquer escala
        // (Pequena, Média, Grande e a da galeria), sem ser ampliado pronto.
        function test_medidasInteiras_data() {
            return Styles.styles.map(s => ({ tag: s.id, id: s.id }))
        }

        function test_medidasInteiras(row) {
            capsule.styleId = row.id
            capsule.state = 2
            const item = capsule.styleItem
            // Todo estilo desenha no próprio tamanho: sem designWidth e
            // designHeight, o único jeito de ter tamanho seria ampliar o
            // desenho pronto, que tira tudo da grade de pixels.
            verify(item.designWidth > 0 && item.designHeight > 0, "tamanho de desenho declarado")
            for (const u of [0.62, 0.85, 1, 1.2]) {
                capsule.unit = u
                compare(item.unit, u)
                compare(item.implicitWidth, Math.round(item.designWidth * u), "largura na escala " + u)
                compare(item.implicitHeight, Math.round(item.designHeight * u), "altura na escala " + u)
                compare(item.scale, 1, "nada de ampliar o desenho pronto")
                compare(item.parent.scale, 1, "nem o Loader")
                verify(item.y === Math.round(item.y), "na grade: y " + item.y)
            }
            capsule.unit = Qt.binding(() => capsule.sizeScale)
            capsule.state = 0
        }

        // A velocidade das animações do Plasma (Kirigami.Units) vale para a
        // cápsula: as durações da tabela de movimento acompanham a do
        // longDuration (200 ms na velocidade padrão; zero desliga).
        function test_movimentoSegueOPlasma() {
            // A tabela na velocidade do Plasma: o dobro com o longDuration em
            // 400 ms (lento), zero com ele em 0 (animações desligadas).
            compare(Tokens.motionAt(400).fade, Tokens.motion.fade * 2, "Plasma lento")
            compare(Tokens.motionAt(400).morph, Tokens.motion.morph * 2, "Plasma lento")
            compare(Tokens.motionAt(200).rise, Tokens.motion.rise, "velocidade padrão")
            compare(Tokens.motionAt(0).pop, 0, "animação desligada")
            // E o estilo usa a do Kirigami de agora (só leitura no QML).
            const now = Tokens.motionAt(Kirigami.Units.longDuration)
            for (const key in Tokens.motion) {
                compare(capsule.styleItem.motion[key], now[key], key)
            }
        }

        function test_tonsDeEstadoSaoOsDaJanela() {
            // O aviso no claro é o âmbar de forma (Tokens.notice): o da janela
            // é tom de texto, e numa forma grande virava bronze.
            const expected = { 3: Brand.info, 4: Brand.success, 5: Brand.danger, 6: Brand.info,
                               7: Brand.accent, 8: Tokens.notice }
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                for (const state in expected) {
                    capsule.state = Number(state)
                    compare(capsule.tone, Qt.color(expected[state](dark)), "estado " + state)
                    verify(ratio(capsule.tone, Tokens.body(dark)) >= 3, "estado " + state + " lê sobre o corpo")
                }
            }
            compare(Tokens.notice(true), Brand.warning(true), "no escuro, o âmbar da janela")
            capsule.state = 0
        }

        function test_sinalLeSobreOTom() {
            // O ✓, o ! e o i pintados sobre um selo da cor do estado: a tinta
            // que o Tokens.onTone escolhe lê a 4,5:1 sobre todo tom, nos dois
            // temas (no claro, o branco não lê sobre o âmbar do aviso).
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                for (const state of [3, 4, 5, 6, 7, 8]) {
                    capsule.state = state
                    const sinal = Tokens.onTone(dark, capsule.tone)
                    verify(ratio(sinal, capsule.tone) >= 4.5,
                           (dark ? "escuro" : "claro") + ", estado " + state + ": " + ratio(sinal, capsule.tone).toFixed(2) + ":1")
                }
            }
            capsule.state = 0
        }

        function test_prontoNaoTemACorDeGravando() {
            // O pronto é o turquesa da janela. Numa cápsula da mesma família
            // de cor (o ciano do Neon, a Turquesa da paleta), pronto e
            // gravando teriam a mesma cor, e de canto de olho só o ícone os
            // separaria: aí o pronto vai para o verde irmão dele.
            // O matiz do OKLCH em graus (o rgbToOklch devolve radianos).
            const matiz = c => Tokens.rgbToOklch(Tokens.toRgb(c))[2] * 180 / Math.PI
            const distancia = (a, b) => {
                const d = Math.abs(matiz(a) - matiz(b)) % 360
                return Math.min(d, 360 - d)
            }
            const casos = [{ style: "neon", color: "" }, { style: "classica", color: "#1fd1c1" }]
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                for (const c of casos) {
                    capsule.styleId = c.style
                    capsule.colorChoice = c.color
                    capsule.state = 2
                    // Cópia: a cor lida no JS é uma referência à propriedade,
                    // relida depois da troca de estado.
                    const gravando = capsule.tone.toString()
                    capsule.state = 4
                    verify(distancia(capsule.tone, gravando) >= 30,
                           c.style + " " + c.color + ": pronto a " + distancia(capsule.tone, gravando).toFixed(0) + "° de gravando")
                    verify(ratio(capsule.tone, Tokens.body(dark)) >= 3, c.style + ": pronto lê sobre o corpo")
                }
                // Quem não se confunde fica com o turquesa da janela.
                capsule.styleId = "classica"
                capsule.colorChoice = ""
                compare(capsule.tone, Qt.color(Brand.success(dark)), "Clássica")
            }
            capsule.state = 0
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
