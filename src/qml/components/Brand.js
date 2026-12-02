.pragma library

/*
 * Paleta e medidas da janela de Configurações, num lugar só.
 *
 * A identidade é a do banner do README (docs/assets/banner.svg): violeta
 * #7c5cff → turquesa #1fd1c1, coral #ff6b7a nas ondas, ícone num quadrado
 * arredondado violeta. Cada cor tem par claro/escuro, e quem escolhe é o tema
 * do sistema: `dark` vem de isDark(Kirigami.Theme.backgroundColor) em cada
 * componente. Biblioteca JS, e não singleton QML, porque o qmllint do
 * verificar.sh roda sobre os fontes sem o caminho do build (um `import surr`
 * não resolveria) — e escopo dinâmico quebraria o componente fora da janela,
 * como no teste do GrowingTextArea.
 *
 * Contrastes (WCAG 2.2) medidos por tools/design/tokens.py em toda superfície
 * onde o par aparece: texto ≥ 4,5:1 (inclusive o terciário), componentes e
 * bordas de campo ≥ 3:1, texto sobre preenchimento ≥ 4,5:1. Valores
 * derivados em OKLCH (mesmo matiz, só a luminosidade ajustada) e gravados em
 * hex; o porquê de cada escolha está em docs/design/SISTEMA-VISUAL.md.
 */

// ---- Marca ---------------------------------------------------------------
var violet = "#7c5cff"
var violetSoft = "#a48bff"
var violetDeep = "#5a3df0"
var orchid = "#b57cff"
var teal = "#1fd1c1"

// Um par de cores (claro → escuro do gradiente) por página, pelo índice na
// lista lateral (Settings.qml). Todas saem do espectro do banner; nenhuma
// página repete a vizinha. Desde a 0.4 a Cápsula ocupa o índice 3, e a
// lista tem 11 páginas para 10 pares: o Aplicativo (10) volta ao violeta da
// marca, que é a cor do próprio surr (decisão registrada no plano do refino
// visual). Alguns lugares usam um par fixo, pelo índice: o Ditado usa o 4 e
// o 2; a Transcrição, o 0, o 5 e o 1; o erro do Histórico, o 2; Modelos, o 1.
var hues = [
    ["#a48bff", "#5a3df0"], // 0 Transcrição — violeta
    ["#3fd8c8", "#0e8f9e"], // 1 Modelos locais — turquesa
    ["#ff8a96", "#e0405a"], // 2 Ditado — coral
    ["#ffc56b", "#e8840c"], // 3 Cápsula — âmbar
    ["#e08bff", "#9437e6"], // 4 Vocabulário — orquídea
    ["#7cc4ff", "#2f6ff0"], // 5 Pós-processamento — azul
    ["#5eead4", "#7c5cff"], // 6 Histórico — turquesa → violeta
    ["#ff9ec4", "#d6407e"], // 7 Arquivo — rosa
    ["#8ee6a8", "#1f9e74"], // 8 Áudio — verde
    ["#c4b5fd", "#6d5bd0"]  // 9 Colagem — lavanda (10 Aplicativo volta ao 0)
]

function hue(index) {
    var i = index < 0 ? 0 : index
    return hues[i % hues.length]
}

/// A cor da barra de onda na posição t (0–1): coral → orquídea → turquesa,
/// o gradiente das barras da cápsula no banner.
function waveColor(t) {
    var stops = [[255, 107, 122], [181, 124, 255], [63, 216, 200]]
    var x = Math.max(0, Math.min(1, t)) * 2
    var i = Math.min(1, Math.floor(x))
    var f = x - i
    var hex = "#"
    for (var c = 0; c < 3; ++c) {
        var v = Math.round(stops[i][c] + (stops[i + 1][c] - stops[i][c]) * f).toString(16)
        hex += v.length < 2 ? "0" + v : v
    }
    return hex
}

// ---- Utilidades ----------------------------------------------------------
/// "#rrggbb" + opacidade (0–1) → "#aarrggbb", o formato de cor com alfa do QML.
function alpha(hex, opacity) {
    var a = Math.round(Math.max(0, Math.min(1, opacity)) * 255).toString(16)
    return "#" + (a.length < 2 ? "0" + a : a) + hex.substring(1)
}

/// Escuro quando a luminância relativa do fundo do sistema fica abaixo do meio.
function isDark(color) {
    return (0.2126 * color.r + 0.7152 * color.g + 0.0722 * color.b) < 0.5
}

// ---- Superfícies -----------------------------------------------------------
function windowBg(d) { return d ? "#121120" : "#f6f5fb" }
function sidebarBg(d) { return d ? "#0d0c18" : "#eeecf6" }
function card(d) { return d ? "#1a1929" : "#ffffff" }
function cardHover(d) { return d ? "#201f31" : "#fbfaff" }
/// Fundo de campo, trilho e controle segmentado: um degrau abaixo do cartão.
function inset(d) { return d ? "#131222" : "#f3f2f9" }
function raised(d) { return d ? "#2a2840" : "#ffffff" }
function border(d) { return d ? alpha("#ffffff", 0.09) : alpha("#1b1640", 0.09) }
function borderStrong(d) { return d ? alpha("#ffffff", 0.18) : alpha("#1b1640", 0.20) }
/// Borda de campo e contorno de componente (campo, rádio, interruptor
/// desligado): 3:1 contra o cartão e contra o inset (WCAG 1.4.11). Medido:
/// escuro 3,16:1 e 3,15:1; claro 3,35:1 e 3,27:1 (antes 2,0:1 e 1,8:1).
function fieldBorder(d) { return d ? alpha("#ffffff", 0.35) : alpha("#1b1640", 0.50) }
/// O mesmo contorno sob o mouse: um degrau acima do repouso. (Antes o hover
/// usava o borderStrong, mais fraco que o fieldBorder: a borda enfraquecia
/// quando o mouse chegava.) 5,5:1 no cartão, nos dois temas.
function fieldBorderHover(d) { return d ? alpha("#ffffff", 0.52) : alpha("#1b1640", 0.66) }
/// O trilho do interruptor desligado (o contorno a 3:1 vem do fieldBorder).
function trackOff(d) { return d ? "#3a3852" : "#d6d3e4" }
function divider(d) { return d ? alpha("#ffffff", 0.07) : alpha("#1b1640", 0.07) }
function hover(d) { return d ? alpha("#ffffff", 0.06) : alpha("#1b1640", 0.05) }
function pressed(d) { return d ? alpha("#ffffff", 0.10) : alpha("#1b1640", 0.09) }
/// Sombra de controle pequeno (alça do deslizante, item do segmentado): uma
/// camada só, na mesma tinta da escala de elevação (nunca preto puro).
function shadow(d) { return d ? alpha("#05040c", 0.42) : alpha("#2a2060", 0.10) }
function shadowStrong(d) { return d ? alpha("#05040c", 0.60) : alpha("#2a2060", 0.20) }
function scrim(d) { return d ? alpha("#05040c", 0.62) : alpha("#1b1640", 0.30) }

// ---- Texto ----------------------------------------------------------------
function text(d) { return d ? "#f1effa" : "#1b1830" }
function text2(d) { return d ? "#aaa5c3" : "#5c5873" }
/// O terceiro degrau: títulos de seção da barra lateral, dica de campo vazio,
/// ícones de apoio. É texto que se lê, então também tem 4,5:1 em toda
/// superfície (pior caso: escuro 4,9:1 no cartão; claro 4,55:1 na barra
/// lateral). Antes ficava entre 2,96:1 e 4,42:1.
function text3(d) { return d ? "#8a85a0" : "#6b697e" }

// ---- Acento e estados -------------------------------------------------------
function accent(d) { return d ? "#a48bff" : "#5b3df0" }
/// Preenchimento do botão principal: o texto branco por cima pede 4,5:1
/// (escuro 4,71:1; antes #7c5cff, 4,35:1).
function accentFill(d) { return d ? "#7656f8" : "#6246ea" }
function accentSoft(d) { return d ? alpha("#7c5cff", 0.20) : alpha("#6246ea", 0.10) }
function accentGlow(d) { return d ? alpha("#7c5cff", 0.45) : alpha("#6246ea", 0.30) }
var onAccent = "#ffffff"

function success(d) { return d ? "#3fd8c8" : "#0b7a6f" }
function successSoft(d) { return d ? alpha("#3fd8c8", 0.14) : alpha("#0b7a6f", 0.10) }
function warning(d) { return d ? "#ffc857" : "#8a5a00" }
function warningSoft(d) { return d ? alpha("#ffc857", 0.14) : alpha("#c98a00", 0.12) }
function danger(d) { return d ? "#ff7a88" : "#c0283c" }
/// Preenchimento do botão de perigo: branco por cima a 4,74:1 no escuro
/// (antes #e5485c, 3,88:1).
function dangerFill(d) { return d ? "#d4364d" : "#d4364a" }
function dangerSoft(d) { return d ? alpha("#ff6b7a", 0.14) : alpha("#d4364a", 0.09) }

/// Trabalhando (a cápsula transcrevendo ou carregando): o azul da família do
/// Histórico. 7,0:1 no cartão escuro, 5,7:1 no claro.
function info(d) { return d ? "#60aaf3" : "#2663c9" }

/// Cor e fundo de um tom nomeado (chips, avisos, botões).
function tone(name, d) {
    switch (name) {
    case "success": return success(d)
    case "warning": return warning(d)
    case "danger": return danger(d)
    case "accent": return accent(d)
    case "info": return info(d)
    default: return text2(d)
    }
}
function toneSoft(name, d) {
    switch (name) {
    case "success": return successSoft(d)
    case "warning": return warningSoft(d)
    case "danger": return dangerSoft(d)
    case "accent": return accentSoft(d)
    default: return hover(d)
    }
}

// ---- Elevação ---------------------------------------------------------------
// Uma luz só, de cima: toda sombra cai para baixo, nunca para o lado. Cada
// degrau tem duas camadas, a de contato (curta, colada, mais escura) e a
// ambiente (larga, suave), na cor do texto (violeta quase preto), nunca
// cinza. No escuro a sombra quase não se vê: o degrau sobe também pela cor da
// superfície e por uma linha de luz no topo (sheen). Desenho: Elevation.qml.
//   flat     — nada; separa-se pela borda (linhas, campos, chips)
//   card     — cartões das páginas
//   floating — barra de ações, menus, dicas, avisos
//   overlay  — diálogos
//   window   — a sombra da própria janela, desenhada pelo KWin
//              (WindowShadow.h repete os números; o WindowShadowTest
//              confere). A ambiente vai a 56 px, o alcance da sombra do
//              Breeze nas outras janelas, medido no KWin aninhado em
//              2026-12-02: com 30 px a janela parecia colada no fundo.
// [y, tamanho] da camada de contato e da ambiente; alfa claro e escuro.
var elevations = {
    flat: null,
    card: { contact: [1, 3], ambient: [4, 14], alpha: [0.07, 0.05], alphaDark: [0.34, 0.22] },
    floating: { contact: [2, 6], ambient: [8, 24], alpha: [0.10, 0.09], alphaDark: [0.40, 0.30] },
    overlay: { contact: [4, 10], ambient: [16, 40], alpha: [0.14, 0.12], alphaDark: [0.48, 0.38] },
    window: { contact: [2, 8], ambient: [10, 56], alpha: [0.16, 0.25], alphaDark: [0.50, 0.34] }
}
/// A cor da sombra (com alfa) do degrau, camada "contact" ou "ambient".
function shadowTint(level, layer, d) {
    var e = elevations[level]
    if (!e) {
        return "transparent"
    }
    var a = (d ? e.alphaDark : e.alpha)[layer === "contact" ? 0 : 1]
    return d ? alpha("#05040c", a) : alpha("#2a2060", a)
}
/// [y, tamanho] da camada do degrau.
function shadowShape(level, layer) {
    var e = elevations[level]
    return e ? (layer === "contact" ? e.contact : e.ambient) : [0, 0]
}
/// A linha de luz no topo de uma superfície elevada, no escuro (no claro,
/// a sombra já conta a altura).
function sheen(d) { return d ? alpha("#ffffff", 0.07) : alpha("#ffffff", 0) }
// ---- Tipografia ---------------------------------------------------------------
// Poucos tamanhos, todos relativos à fonte do sistema: quem aumenta a fonte
// do Plasma aumenta a janela inteira. Abaixo do corpo, a fonte pequena do
// tema; acima, uma escala de terça maior (×1,25 por degrau: 1,25, 1,55 e
// 1,9 são 1,25¹, 1,25² e 1,25³ arredondados).
/// × fonte pequena: os rótulos de grupo da barra lateral, em caixa alta.
var typeOverline = 0.92
/// × fonte do corpo: o título de diálogo e de estado vazio.
var typeHeading = 1.25
/// × fonte do corpo: o nome do app (barra lateral e página Aplicativo), com
/// o espaçamento apertado que o nome pede nesse tamanho.
var typeDisplay = 1.55
var displayLetterSpacing = -0.6
/// × fonte do corpo: o título da página.
var typeTitle = 1.9
/// Algarismos de mesma largura (OpenType "tnum"), para número que muda na
/// tela (progresso, volume, passo, relógio) não fazer o texto dançar.
var tabular = { "tnum": 1 }

/*
 * Quebra de linha à moda da tipografia, para frase que quebra (subtítulo da
 * página, descrição de linha e de cartão): a última palavra nunca fica
 * sozinha na última linha, e a palavra de uma letra (o, a, e, é) não termina
 * a linha, vai junto da seguinte. Só troca espaços por espaços inseparáveis
 * (U+00A0); o texto e a largura são os mesmos. Durante o refino, "lugar."
 * ficava sozinho no subtítulo da Cápsula a 980×700, "coloridas." na galeria,
 * e "Escolha o" terminava a linha a 760×520 (revisão "olho fresco").
 */
function typeset(text) {
    var words = String(text).split(" ")
    if (words.length < 2) {
        return text
    }
    var out = words[0]
    for (var i = 1; i < words.length; ++i) {
        var keep = i === words.length - 1 || words[i - 1].length === 1
        out += (keep ? "\u00a0" : " ") + words[i]
    }
    return out
}

// ---- Peças de controle -------------------------------------------------------
/// O contraste mínimo do ícone de linha sobre o quadradinho tingido dele
/// (RowText): o de componente no claro, mais alto no escuro, em que a razão
/// do WCAG 2 superestima a cor escura sobre fundo escuro.
var rowIconContrast = { light: 3.0, dark: 4.5 }
/// O trilho vazio da barra de progresso e do deslizante.
function track(d) { return d ? "#2e2c44" : "#e2dfee" }
/// A bolinha do interruptor e do deslizante, e a sombra curta dela.
var knob = "#ffffff"
var knobShadow = alpha("#140a33", 0.35)
/// O brilho que corre na barra de progresso.
var shimmer = alpha("#ffffff", 0.5)
/// A camada de estado do botão cheio (o hover clareia, o aperto escurece) e
/// o fio de luz no topo dele.
var fillHover = alpha("#ffffff", 0.12)
var fillPressed = alpha("#000000", 0.14)
var fillSheen = alpha("#ffffff", 0.28)
/// O botão de fechar a janela, sob o mouse e apertado.
function closeFill(down) { return down ? "#c42b3c" : "#e0455a" }
/// O quadrado de ícone apagado (modelo ainda não baixado): o par do gradiente.
function mutedHue(d) { return d ? ["#3a3852", "#2a2840"] : ["#e4e1ef", "#d2cee3"] }
/// A tecla desenhada do atalho: a base (a espessura), a face (de cima para
/// baixo) e a borda.
function keycapBase(d) { return d ? "#07060f" : "#c4bfda" }
function keycapFace(d) { return d ? ["#38355a", "#29273f"] : ["#ffffff", "#f0eef8"] }
function keycapBorder(d) { return d ? alpha("#ffffff", 0.16) : alpha("#1b1640", 0.14) }
/// O contorno da amostra de cor, que aparece sobre qualquer cor de amostra.
function swatchRing(d) { return alpha(d ? "#ffffff" : "#1b1640", 0.16) }
/// O reflexo da amostra "Automática".
var swatchGleam = alpha("#ffffff", 0.55)
/// O arco-íris da amostra "Personalizada" (qualquer cor), em volta do disco.
var rainbow = ["#ff5f6d", "#ffc857", "#4cd964", "#1fd1c1", "#4f8cff", "#b57cff", "#ff5f6d"]
/// O pegador do seletor de cor: anel branco e um fio escuro por fora, que
/// aparecem sobre qualquer cor do plano.
var handleRing = "#ffffff"
var handleRingOuter = alpha("#000000", 0.35)

// ---- A cena da prévia da cápsula ----------------------------------------------
/// O papel de parede do palco e das miniaturas da galeria: o mesmo do
/// laboratório (tools/capsulas), para a prévia e a prova verem a mesma cena.
function wallpaper(light) {
    return light ? { from: "#dfe6f3", to: "#f6efe7", blobA: "#9b8cff", blobB: "#5fe0cf", strength: 0.38 }
                 : { from: "#241b3a", to: "#0f1d33", blobA: "#7c5cff", blobB: "#1fd1c1", strength: 0.42 }
}
/// O painel de mentira embaixo do palco: o vidro, os "aplicativos" (cores
/// do Breeze) e o relógio.
function stagePanel(light) { return light ? alpha("#ffffff", 0.62) : alpha("#0a0a17", 0.62) }
var stageApps = ["#7c5cff", "#3daee9", "#f67400", "#27ae60", "#da4453"]
function stageInk(light) { return light ? "#3a3650" : "#d9d5ea" }

/// A borda de luz de um quadrado de cor (a marca, o ícone de cada página, o
/// estado vazio), nos dois temas: luz de cima, 1 px por dentro da borda, que
/// se apaga até a metade. Mais forte que o sheen porque fica sobre cor
/// saturada. (Antes era uma borda branca a 25–28 % na beirada, que se
/// misturava com o fundo de fora e virava um anel acinzentado.)
var markSheen = alpha("#ffffff", 0.45)

// ---- Movimento ----------------------------------------------------------------
// Uma tabela só, em múltiplos das unidades do Kirigami (que seguem a
// velocidade de animação escolhida no Plasma; zero desliga tudo):
//   micro    — hover, pressionado, foco: Kirigami.Units.shortDuration
//   state    — trocas de estado, cor, borda: Kirigami.Units.longDuration
//   move     — algo que se desloca ou muda de tamanho: longDuration × 1,5
//   ambient  — troca de papel de parede, mudança de página: longDuration × 2
// Saída de tela e entrada usam Easing.OutCubic; só o que "pousa" (selo,
// marcação) usa Easing.OutBack.
var motionMove = 1.5
var motionAmbient = 2

// ---- Medidas ---------------------------------------------------------------
// Em múltiplos do gridUnit do Kirigami (que segue a fonte do sistema), para
// a janela crescer junto quando o usuário aumenta a fonte.
var radiusCard = 14
var radiusControl = 10
var radiusSmall = 7
var contentMaxUnits = 40
