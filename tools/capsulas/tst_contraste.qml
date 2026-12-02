/*
 * Contraste medido de cada estilo da cápsula: estilo × tema × papel de parede
 * × fase. Lê o QML direto de src/qml/capsules, sem compilar nada.
 *
 *   QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner \
 *       -input <repo>/tools/capsulas/tst_contraste.qml [Contraste::test_estilo:<id>]
 *
 * (com GPU: o mesmo dentro de xvfb-run … QT_QPA_PLATFORM=xcb, como o
 * laboratório). Cada linha "CONTRASTE" da saída é uma medida:
 * estilo, tema, fundo, fase, o texto (só o tamanho, nunca o conteúdo),
 * a cor do texto, a cor do corpo atrás dele e a razão WCAG.
 *
 * Como mede: a cor do texto é a declarada (com a opacidade dele e a dos
 * pais); o fundo é o que está desenhado de verdade na caixa do texto, na
 * imagem da cena (vidro sobre o papel de parede incluído). Em cada fileira
 * de pixels da caixa, cada pixel é um candidato a fundo: os que ficam a até
 * 5 % da maior razão tinta × pixel da fileira são o corpo entre as letras,
 * e o fundo da fileira é a mediana deles, sem depender de quanto traço a
 * fileira tem (o pior do grupo seria a borda suavizada mais fraca da letra,
 * ou uma franja de subpixel). Fileira com menos de 3 pixels de corpo (o
 * traço de cima do "T" e as serifas do "INIT" em negrito monoespaçado)
 * fica de fora: ali o grupo seria quase só franja. Só
 * contam as fileiras com traço de letra (algum pixel a menos de 1,6:1 da
 * tinta): a caixa do texto é mais alta que as letras e, numa pílula
 * compacta (Mínima), a primeira e a última fileira caem na borda, onde não
 * há letra nenhuma. Vale a pior fileira: fundo listrado (as linhas de
 * varredura do Terminal) entra na conta. Cada reprovação salva a cena em
 * PNG na pasta atual, para ser vista. Texto de 3 caracteres ou mais pede 4,5:1; um
 * sinal de 1 ou 2 (✓, i), 3:1 (forma de estado), medido na caixa alargada
 * 6 px para cada lado, porque a dele é quase só o traço.
 *
 * Brilho e halo de texto (Neon, Terminal) são cópias do mesmo texto, com
 * alfa baixo, no mesmo lugar ou a 1–2 px: de cada grupo de textos iguais e
 * vizinhos só o mais opaco é medido, porque é o que se lê; as cópias são
 * decoração atrás dele.
 *
 * Mede a cena parada (live = false, como a miniatura da galeria): no meio
 * de um piscar (o ponto do REC do Terminal) a medida pegaria a metade
 * apagada do ciclo.
 *
 * Os fundos são os do laboratório (escuro e claro, com manchas de cor) e os
 * extremos, preto e branco puros: é onde um corpo translúcido mais perde.
 */
import QtQuick
import QtQuick.Shapes
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles

Item {
    id: lab
    width: 760
    height: 240

    /// "escuro" | "claro" | "preto" | "branco"
    property string backdrop: "escuro"
    readonly property bool light: backdrop === "claro" || backdrop === "branco"
    readonly property bool plain: backdrop === "preto" || backdrop === "branco"

    Rectangle {
        id: stage
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop {
                position: 0
                color: lab.plain ? (lab.light ? "#ffffff" : "#000000") : (lab.light ? "#dfe6f3" : "#241b3a")
            }
            GradientStop {
                position: 1
                color: lab.plain ? (lab.light ? "#ffffff" : "#000000") : (lab.light ? "#f6efe7" : "#0f1d33")
            }
        }

        // As manchas do laboratório (só nos fundos com cor).
        Repeater {
            model: [
                { x: 0.22, y: 0.3, r: 160, c: "#7c5cff" },
                { x: 0.8, y: 0.75, r: 190, c: "#1fd1c1" }
            ]
            delegate: Shape {
                id: blob
                required property var modelData
                visible: !lab.plain
                x: stage.width * modelData.x - modelData.r
                y: stage.height * modelData.y - modelData.r
                width: modelData.r * 2
                height: modelData.r * 2
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: blob.modelData.r
                        centerY: blob.modelData.r
                        focalX: centerX
                        focalY: centerY
                        centerRadius: blob.modelData.r
                        GradientStop { position: 0; color: Qt.alpha(blob.modelData.c, lab.light ? 0.28 : 0.35) }
                        GradientStop { position: 1; color: Qt.alpha(blob.modelData.c, 0) }
                    }
                    PathRectangle { width: blob.width; height: blob.height }
                }
            }
        }

        CapsuleView {
            id: capsule
            anchors.centerIn: parent
            width: canvasWidth
            height: canvasHeight
        }
    }

    TestCase {
        name: "Contraste"
        when: windowShown

        function init() {
            failOnWarning(/./)
            capsule.live = true
            capsule.sizeId = "medium"
            capsule.placement = "bottom"
            capsule.colorChoice = ""
            capsule.themeChoice = "dark"
            capsule.state = 0
            lab.backdrop = "escuro"
        }

        function test_estilo_data() {
            return Styles.styles.map(st => ({ tag: st.id, id: st.id }))
        }

        function channel(c) {
            return c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4)
        }

        function luminance(r, g, b) {
            return 0.2126 * channel(r) + 0.7152 * channel(g) + 0.0722 * channel(b)
        }

        function ratio(a, b) {
            const hi = Math.max(a, b)
            const lo = Math.min(a, b)
            return (hi + 0.05) / (lo + 0.05)
        }

        function hex(r, g, b) {
            const h = v => ("0" + Math.round(v * 255).toString(16)).slice(-2)
            return "#" + h(r) + h(g) + h(b)
        }

        /// Todo Text visível do estilo, com a opacidade efetiva.
        function texts(item, acc) {
            for (let i = 0; i < item.children.length; ++i) {
                const child = item.children[i]
                if (!child.visible) {
                    continue
                }
                if (child instanceof Text && child.text.length > 0) {
                    let alpha = 1
                    for (let p = child; p && p !== capsule; p = p.parent) {
                        alpha *= p.opacity
                    }
                    if (alpha > 0.05) {
                        acc.push({ item: child, alpha: alpha })
                    }
                }
                texts(child, acc)
            }
            return acc
        }

        /// A razão do texto sobre o fundo de uma fileira da imagem: dos
        /// pixels a até 5 % da maior razão tinta × pixel (o corpo), a mediana,
        /// com a tinta composta sobre o próprio pixel (texto translúcido).
        /// Devolve [razão, fundo, tem traço].
        function rowRatio(image, x0, x1, y, ink, a) {
            const all = []
            for (let x = x0; x <= x1; ++x) {
                const bg = [image.red(x, y) / 255, image.green(x, y) / 255, image.blue(x, y) / 255]
                const mixed = [0, 1, 2].map(k => ink[k] * a + bg[k] * (1 - a))
                all.push([ratio(luminance(mixed[0], mixed[1], mixed[2]), luminance(bg[0], bg[1], bg[2])), bg])
            }
            const best = Math.max(...all.map(e => e[0]))
            const stroke = Math.min(...all.map(e => e[0])) < 1.6
            const body = all.filter(e => e[0] >= best * 0.95)
            body.sort((p, q) => p[0] - q[0])
            const mid = body[Math.floor(body.length / 2)]
            return [mid[0], mid[1], stroke && body.length >= 3]
        }

        /// O texto que se lê: de cada grupo de cópias (mesmo texto, a até
        /// 3 px), o mais opaco.
        function readable(found) {
            const out = []
            for (const t of found) {
                t.pos = t.item.mapToItem(stage, 0, 0)
                const twin = out.findIndex(o => o.item.text === t.item.text
                                           && Math.abs(o.pos.x - t.pos.x) <= 3
                                           && Math.abs(o.pos.y - t.pos.y) <= 3)
                if (twin < 0) {
                    out.push(t)
                } else if (t.alpha * t.item.color.a > out[twin].alpha * out[twin].item.color.a) {
                    out[twin] = t
                }
            }
            return out
        }

        /// Mede cada texto legível da cena; devolve as reprovações.
        function measure(styleId, theme, phaseName) {
            const failures = []
            const image = grabImage(stage)
            const found = readable(texts(capsule.styleItem, []))
            verify(found.length > 0, styleId + " " + phaseName + ": nenhum texto visível")
            for (const t of found) {
                const pos = t.pos
                const x0 = Math.max(0, Math.ceil(pos.x) + 1)
                const x1 = Math.min(stage.width - 1, Math.floor(pos.x + t.item.width) - 2)
                const top = Math.max(0, Math.ceil(pos.y))
                const bottom = Math.min(stage.height - 1, Math.floor(pos.y + t.item.height) - 1)
                if (x1 < x0 || bottom <= top) {
                    continue
                }
                const a = t.alpha * t.item.color.a
                const ink = [t.item.color.r, t.item.color.g, t.item.color.b]
                const sign = t.item.text.length <= 2
                const left = sign ? Math.max(0, x0 - 6) : x0
                const right = sign ? Math.min(stage.width - 1, x1 + 6) : x1
                let worst = 99
                let worstBg = null
                for (let y = top; y <= bottom; ++y) {
                    const [r, bg, stroke] = rowRatio(image, left, right, y, ink, a)
                    if (!stroke) {
                        continue
                    }
                    if (r < worst) {
                        worst = r
                        worstBg = bg
                    }
                }
                if (worstBg === null) {
                    continue
                }
                const need = sign ? 3 : 4.5
                console.log(["CONTRASTE", styleId, theme, lab.backdrop, phaseName,
                             sign ? "sinal" : "texto(" + t.item.text.length + ")",
                             hex(ink[0], ink[1], ink[2]) + (a < 0.99 ? "@" + a.toFixed(2) : ""),
                             hex(worstBg[0], worstBg[1], worstBg[2]),
                             worst.toFixed(2)].join("\t"))
                if (worst < need) {
                    image.save(["reprovado", styleId, theme, lab.backdrop, phaseName].join("-") + ".png")
                    failures.push(theme + " sobre " + lab.backdrop + ", " + phaseName + ": "
                                  + worst.toFixed(2) + ":1 (mínimo " + need + ")")
                }
            }
            return failures
        }

        function test_estilo(row) {
            capsule.styleId = row.id
            capsule.live = false
            capsule.level = 0.7
            capsule.seconds = 3.2
            const phases = [
                [1, "preparando", ""],
                [2, "gravando", ""],
                [3, "transcrevendo", ""],
                [4, "pronto", ""],
                [5, "erro", "A Groq recusou a chave de API."],
                [6, "carregando", ""],
                [7, "refinando", ""],
                [8, "aviso", "Não ouvi fala"]
            ]
            let failures = []
            for (const [state, name, message] of phases) {
                capsule.message = message
                capsule.state = state
                wait(650)
                for (const theme of ["escuro", "claro"]) {
                    capsule.themeChoice = theme === "claro" ? "light" : "dark"
                    wait(450)
                    for (const backdrop of ["escuro", "claro", "preto", "branco"]) {
                        lab.backdrop = backdrop
                        wait(60)
                        failures = failures.concat(measure(row.id, theme, name))
                    }
                }
                capsule.themeChoice = "dark"
                lab.backdrop = "escuro"
            }
            capsule.state = 0
            wait(300)
            // Todas as medidas saem antes do veredito: uma reprovação não
            // esconde as outras.
            verify(failures.length === 0, failures.join("; "))
        }
    }
}
