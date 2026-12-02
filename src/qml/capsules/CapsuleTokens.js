.pragma library
.import "../components/Brand.js" as Brand

/*
 * As cores da cápsula nos dois temas, num lugar só. Todo estilo lê daqui o
 * que é comum (estados, corpo sólido, texto, sombra, a cor escolhida no tema);
 * o que é só dele (o vidro da Aurora, o fósforo do Terminal) fica no próprio
 * arquivo, sempre em par `s.dark ? escuro : claro`.
 *
 * Regras (docs/design/SISTEMA-VISUAL.md, "A cápsula"):
 *  - A cápsula clara é desenhada, nunca a escura invertida.
 *  - O corpo é opaco (ou quase): o contraste do texto não depende do papel de
 *    parede. Texto ≥ 4,5:1 sobre o corpo; ponto, barras e selo ≥ 3:1.
 *  - Os tons de estado são os da janela (Brand.js): erro, pronto, aviso e
 *    refinando têm o mesmo par claro/escuro dos chips e avisos da janela, e
 *    trabalhando é o `info`. Gravando é a cor da cápsula.
 *  - O estado nunca depende só da cor: cada fase tem texto e forma próprios.
 *  - A sombra conta uma luz só, de cima, em duas camadas tingidas (contato e
 *    ambiente); no software ela não existe, e a borda basta para separar.
 *
 * Biblioteca JS (e não singleton) pelo mesmo motivo do Brand.js: o qmllint e
 * os testes leem os fontes sem o caminho do build.
 */

// ---- Tema -------------------------------------------------------------------
/// As escolhas da chave Capsule/theme, na ordem da página Cápsula.
var themes = [
    { id: "auto", name: "Automático" },
    { id: "light", name: "Claro" },
    { id: "dark", name: "Escuro" }
]

/// O tema da cápsula: fixado pelo usuário, ou o do sistema ("auto", e
/// qualquer valor desconhecido de um surrrc editado à mão).
function isDark(choice, systemDark) {
    if (choice === "light") {
        return false
    }
    if (choice === "dark") {
        return true
    }
    return systemDark
}

// ---- Corpo sólido (Clássica, Mínima, Ilha, Onda, Espectro…) ----------------
// Escuro: a pílula de sempre. Claro: quase branco com um fio de violeta, como
// as superfícies claras da janela; a borda é o que a separa de um papel de
// parede branco quando não há sombra (renderizador por software).
function body(d) { return d ? "#212126" : "#fbfaff" }
/// A borda já misturada com o corpo (opaca): translúcida, ela deixaria o
/// papel de parede vazar num anel na borda suavizada.
function edge(d) { return d ? "#39393e" : "#d6d3e3" }
/// A linha de luz no topo, dentro da borda: no escuro é o que diz "isto está
/// acima"; no claro, a sombra já diz.
function sheen(d) { return d ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0) }
/// Texto principal (sobre o corpo: escuro 14,3:1; claro 16,6:1).
function ink(d) { return d ? "#f2f2f4" : Brand.text(false) }
/// Texto de apoio (tempo secundário, rótulos pequenos): escuro 7,7:1; claro 6,5:1.
function inkSoft(d) { return d ? "#b3b2bd" : Brand.text2(false) }
/// O texto da mensagem de erro (escuro 9,5:1; claro 5,6:1).
function inkError(d) { return d ? "#ffb4b4" : Brand.danger(false) }
/// O texto do aviso, quando o estilo o tinge (escuro 12,7:1; claro 5,7:1).
function inkNotice(d) { return d ? "#ffe2a6" : Brand.warning(false) }
/// Trilho apagado (barra parada, fundo de medidor).
function track(d) { return d ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0.106, 0.086, 0.251, 0.12) }

// ---- Sombra -----------------------------------------------------------------
// [y, tamanho, alfa] da camada de contato e da ambiente. Cabem na folga de
// 24 px da janela da cápsula: y + tamanho ≤ 22.
var shadowContact = { dark: [2, 4, 0.50], light: [1, 3, 0.16] }
var shadowAmbient = { dark: [5, 16, 0.34], light: [6, 16, 0.14] }
/// A cor da sombra: violeta quase preto, nunca cinza.
function shadowColor(d, layer) {
    var a = (layer === "contact" ? shadowContact : shadowAmbient)[d ? "dark" : "light"][2]
    return d ? Qt.rgba(0.02, 0.016, 0.047, a) : Qt.rgba(0.165, 0.125, 0.376, a)
}
function shadowY(d, layer) {
    return (layer === "contact" ? shadowContact : shadowAmbient)[d ? "dark" : "light"][0]
}
function shadowSize(d, layer) {
    return (layer === "contact" ? shadowContact : shadowAmbient)[d ? "dark" : "light"][1]
}

// ---- Movimento ---------------------------------------------------------------
// Uma linguagem só para os dez estilos: a cápsula aparece, troca de fase e
// some como um objeto, no mesmo ritmo, qualquer que seja o estilo. Antes cada
// um tinha os seus (de 120 a 180 ms para aparecer, de 160 a 320 ms para o
// corpo crescer). Em milissegundos:
//   fade  — opacidade ao aparecer e sumir; texto ou ícone que troca (OutCubic)
//   rise  — subir ao aparecer, texto que desliza (OutCubic)
//   pop   — o corpo cresce ao aparecer, selo que pousa (OutBack, popOvershoot)
//   morph — largura e posição entre fases (OutCubic)
//   level — as barras seguindo o nível do microfone (OutQuad)
// Exceções que são a identidade do estilo, e por isso ficam: a mola da Ilha
// (estica e encolhe), o tubo que liga do Terminal e o piscar do Neon; os
// tempos delas também saem daqui.
// Os valores são os da velocidade padrão do Plasma; o estilo usa
// `s.motion`, que é motionAt(Kirigami.Units.longDuration).
var motion = { fade: 170, rise: 240, pop: 260, morph: 300, level: 90 }
var popOvershoot = 1.3

/// A tabela na velocidade de animação do Plasma: o longDuration do Kirigami
/// vale 200 ms na padrão, cresce no lento e é zero com as animações
/// desligadas (aí a cápsula troca de fase sem transição).
function motionAt(longDuration) {
    var out = {}
    for (var key in motion) {
        out[key] = Math.round(motion[key] * longDuration / 200)
    }
    return out
}

// ---- Estados ----------------------------------------------------------------
/// A cor do estado (o inteiro do OverlayController::State): gravando e
/// preparando são a cor da cápsula; o resto, os tons da janela.
function tone(state, d, accent) {
    switch (state) {
    case 5: return Brand.danger(d)
    case 4: return success(d, accent)
    case 8: return notice(d)
    case 7: return Brand.accent(d)
    case 3:
    case 6: return Brand.info(d)
    default: return accent
    }
}

/*
 * O "pronto" é o turquesa da janela (`Brand.success`, matiz 184° no OKLCH).
 * Numa cápsula da mesma família de cor, pronto e gravando sairiam iguais: o
 * ciano do Neon está a 25° dele, a Turquesa da paleta a 0°, e de canto de
 * olho só o ícone separaria os dois (revisão "olho fresco" da 0.6). Aí o
 * pronto vai para o verde irmão do turquesa: a mesma luminosidade e o mesmo
 * croma do `success` de cada tema, no matiz do verde de antes (#4caf72,
 * 154°); 9,0:1 sobre o corpo escuro e 5,0:1 sobre o claro. Cor sem croma
 * (o Branco) não se confunde com nada.
 */
var successNear = 30
function successGreen(d) { return d ? "#76d698" : "#3b7951" }
function success(d, accent) {
    var a = rgbToOklch(toRgb(accent))
    if (a[1] < 0.05) {
        return Brand.success(d)
    }
    var t = rgbToOklch(toRgb(Brand.success(d)))
    var gap = Math.abs(t[2] - a[2]) * 180 / Math.PI % 360
    return Math.min(gap, 360 - gap) < successNear ? successGreen(d) : Brand.success(d)
}

/*
 * O aviso no claro. O âmbar da janela (`Brand.warning`, #8a5a00) é um tom de
 * texto, 5,7:1 sobre o branco; numa forma grande (a esfera do Orbe, o tubo do
 * Neon, o anel da Aurora) ele vira bronze, quase marrom (revisão "olho
 * fresco" da 0.6). A forma só precisa do piso da cápsula (3,2:1): o mesmo
 * matiz (75° no OKLCH) com mais luz é âmbar de verdade, e o sinal por cima
 * vai na tinta escura (5,5:1), como no escuro e como em toda placa de aviso.
 * O texto do aviso segue no tom de texto (`inkNotice`).
 */
function notice(d) { return d ? Brand.warning(true) : "#be8104" }

/*
 * A cor de um sinal (✓, !, i) desenhado sobre um selo pintado com o tom do
 * estado: a tinta escura ou o branco, o que ler mais sobre ele. No escuro os
 * tons são claros e o branco por cima não lê (1,8:1 no turquesa de pronto,
 * 1,5:1 no âmbar de aviso): sai a tinta (de 6,6:1 a 11,8:1). No claro os tons
 * são escuros e o branco lê (≥ 5,0:1), menos no âmbar do aviso, claro demais
 * para ele (3,3:1): ali a tinta, a 5,5:1. Sem o tom, a regra de cada tema.
 */
var signInk = "#16141f"
function onTone(d, tone) {
    if (tone === undefined) {
        return d ? signInk : "#ffffff"
    }
    var l = luminance(toRgb(tone))
    return contrast(l, luminance(toRgb(signInk))) > contrast(l, 1) ? signInk : "#ffffff"
}
/// O sinal sobre o tom é a tinta escura (e não o branco)?
function signIsInk(d, tone) { return onTone(d, tone) === signInk }

// ---- A cor escolhida, no tema ------------------------------------------------
/// Contraste mínimo da cor da cápsula sobre o corpo (ponto e barras são
/// formas: 3:1, com folga).
var accentContrast = 3.2

/*
 * A cor com o mesmo matiz e croma (OKLCH), com a luminosidade movida só o
 * necessário para ter `ratio` sobre `background`: clareando (`lighten`) ou
 * escurecendo. Já passando, sai igual. Serve para corpo translúcido, em que
 * o fundo é o vidro já composto sobre o papel de parede mais desfavorável
 * (Mínima, Vidro), e para painel com cor própria (Terminal).
 */
function legibleOn(color, background, ratio, lighten) {
    var rgb = toRgb(color)
    var bgLum = luminance(toRgb(background))
    if (contrast(luminance(rgb), bgLum) >= ratio) {
        return hex(rgb)
    }
    var lch = rgbToOklch(rgb)
    var L = lch[0]
    for (var i = 0; i < 100; ++i) {
        L += lighten ? 0.01 : -0.01
        if (L <= 0.02 || L >= 0.99) {
            break
        }
        var out = oklchToRgb(L, lch[1], lch[2])
        if (contrast(luminance(out), bgLum) >= ratio) {
            return hex(out)
        }
    }
    return lighten ? "#ffffff" : "#000000"
}

/*
 * A cor da cápsula no tema: o mesmo matiz, com a luminosidade (OKLCH) movida
 * só o necessário para ter `accentContrast` sobre o corpo. No escuro, as
 * cores do catálogo já passam e saem iguais; no claro, as luminosas (âmbar,
 * turquesa, o verde do Terminal) escurecem até ler sobre o branco.
 *
 * Cor sem croma é o caso-limite: o Branco sobre a cápsula clara vira grafite
 * (o tom do texto, um pouco mais leve), um preto escolhido na escura vira
 * cinza-claro. Cinza no meio do caminho seria uma cor "apagada", não uma
 * escolha.
 */
function adapt(color, d) {
    var rgb = toRgb(color)
    if (contrast(luminance(rgb), luminance(toRgb(body(d)))) >= accentContrast) {
        return hex(rgb)
    }
    if (rgbToOklch(rgb)[1] < 0.03) {
        return d ? "#c9c8d2" : "#3d3a4f"
    }
    return legibleOn(color, body(d), accentContrast, d)
}

// ---- Cor: conversões (sRGB ↔ OKLab, WCAG) ------------------------------------
function toRgb(color) {
    if (typeof color === "string") {
        var h = color.length === 9 ? "#" + color.substring(3) : color // #aarrggbb
        return [parseInt(h.substring(1, 3), 16) / 255, parseInt(h.substring(3, 5), 16) / 255,
                parseInt(h.substring(5, 7), 16) / 255]
    }
    return [color.r, color.g, color.b]
}

function hex(rgb) {
    var out = "#"
    for (var i = 0; i < 3; ++i) {
        var v = Math.round(Math.max(0, Math.min(1, rgb[i])) * 255).toString(16)
        out += v.length < 2 ? "0" + v : v
    }
    return out
}

function toLinear(c) { return c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4) }
function fromLinear(c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * Math.pow(c, 1 / 2.4) - 0.055 }

/// Luminância relativa (WCAG 2.2).
function luminance(rgb) {
    return 0.2126 * toLinear(rgb[0]) + 0.7152 * toLinear(rgb[1]) + 0.0722 * toLinear(rgb[2])
}

function contrast(la, lb) {
    return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05)
}

function rgbToOklch(rgb) {
    var r = toLinear(rgb[0])
    var g = toLinear(rgb[1])
    var b = toLinear(rgb[2])
    var l = Math.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b)
    var m = Math.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b)
    var s = Math.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b)
    var L = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s
    var A = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s
    var B = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    return [L, Math.sqrt(A * A + B * B), Math.atan2(B, A)]
}

function oklabToLinear(L, A, B) {
    var l = L + 0.3963377774 * A + 0.2158037573 * B
    var m = L - 0.1055613458 * A - 0.0638541728 * B
    var s = L - 0.0894841775 * A - 1.2914855480 * B
    l = l * l * l
    m = m * m * m
    s = s * s * s
    return [4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
            -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s]
}

/// OKLCH → sRGB; fora do gamute, o croma encolhe (o matiz e a luminosidade
/// ficam), como faz o CSS.
function oklchToRgb(L, C, H) {
    var lo = 0
    var hi = C
    var best = oklabToLinear(L, 0, 0)
    for (var i = 0; i < 24; ++i) {
        var c = i === 0 ? C : (lo + hi) / 2
        var lin = oklabToLinear(L, c * Math.cos(H), c * Math.sin(H))
        var inside = lin[0] >= -1e-4 && lin[0] <= 1.0001 && lin[1] >= -1e-4 && lin[1] <= 1.0001
                     && lin[2] >= -1e-4 && lin[2] <= 1.0001
        if (inside) {
            best = lin
            if (i === 0) {
                break
            }
            lo = c
        } else {
            hi = c
        }
    }
    return [fromLinear(Math.max(0, best[0])), fromLinear(Math.max(0, best[1])), fromLinear(Math.max(0, best[2]))]
}
