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
 * Contrastes (WCAG 2.2) medidos contra o cartão: texto ≥ 14:1, texto
 * secundário ≥ 6,5:1, acento ≥ 5,8:1 nos dois temas.
 */

// ---- Marca ---------------------------------------------------------------
var violet = "#7c5cff"
var violetSoft = "#a48bff"
var violetDeep = "#5a3df0"
var orchid = "#b57cff"
var teal = "#1fd1c1"

// Um par de cores (claro → escuro do gradiente) por página, na ordem da lista
// lateral. Todas saem do espectro do banner; nenhuma página repete a vizinha.
var hues = [
    ["#a48bff", "#5a3df0"], // Transcrição — violeta
    ["#3fd8c8", "#0e8f9e"], // Modelos locais — turquesa
    ["#ff8a96", "#e0405a"], // Ditado — coral
    ["#ffc56b", "#e8840c"], // Vocabulário — âmbar
    ["#e08bff", "#9437e6"], // Pós-processamento — orquídea
    ["#7cc4ff", "#2f6ff0"], // Histórico — azul
    ["#5eead4", "#7c5cff"], // Arquivo — turquesa → violeta
    ["#ff9ec4", "#d6407e"], // Áudio — rosa
    ["#8ee6a8", "#1f9e74"], // Colagem — verde
    ["#c4b5fd", "#6d5bd0"]  // Aplicativo — lavanda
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
/// Borda de campo: precisa de 3:1 contra o fundo (WCAG 1.4.11).
function fieldBorder(d) { return d ? alpha("#ffffff", 0.22) : alpha("#1b1640", 0.28) }
function divider(d) { return d ? alpha("#ffffff", 0.07) : alpha("#1b1640", 0.07) }
function hover(d) { return d ? alpha("#ffffff", 0.06) : alpha("#1b1640", 0.05) }
function pressed(d) { return d ? alpha("#ffffff", 0.10) : alpha("#1b1640", 0.09) }
function shadow(d) { return d ? alpha("#000000", 0.42) : alpha("#2a2060", 0.10) }
function shadowStrong(d) { return d ? alpha("#000000", 0.60) : alpha("#2a2060", 0.20) }
function scrim(d) { return d ? alpha("#05040c", 0.62) : alpha("#1b1640", 0.30) }

// ---- Texto ----------------------------------------------------------------
function text(d) { return d ? "#f1effa" : "#1b1830" }
function text2(d) { return d ? "#aaa5c3" : "#5c5873" }
/// Só para texto que não precisa ser lido: dica de campo vazio, desabilitado.
function text3(d) { return d ? "#7a7592" : "#8b879f" }

// ---- Acento e estados -------------------------------------------------------
function accent(d) { return d ? "#a48bff" : "#5b3df0" }
function accentFill(d) { return d ? "#7c5cff" : "#6246ea" }
function accentSoft(d) { return d ? alpha("#7c5cff", 0.20) : alpha("#6246ea", 0.10) }
function accentGlow(d) { return d ? alpha("#7c5cff", 0.45) : alpha("#6246ea", 0.30) }
var onAccent = "#ffffff"

function success(d) { return d ? "#3fd8c8" : "#0b7a6f" }
function successSoft(d) { return d ? alpha("#3fd8c8", 0.14) : alpha("#0b7a6f", 0.10) }
function warning(d) { return d ? "#ffc857" : "#8a5a00" }
function warningSoft(d) { return d ? alpha("#ffc857", 0.14) : alpha("#c98a00", 0.12) }
function danger(d) { return d ? "#ff7a88" : "#c0283c" }
function dangerFill(d) { return d ? "#e5485c" : "#d4364a" }
function dangerSoft(d) { return d ? alpha("#ff6b7a", 0.14) : alpha("#d4364a", 0.09) }

/// Cor e fundo de um tom nomeado (chips, avisos, botões).
function tone(name, d) {
    switch (name) {
    case "success": return success(d)
    case "warning": return warning(d)
    case "danger": return danger(d)
    case "accent": return accent(d)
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

// ---- Medidas ---------------------------------------------------------------
// Em múltiplos do gridUnit do Kirigami (que segue a fonte do sistema), para
// a janela crescer junto quando o usuário aumenta a fonte.
var radiusCard = 14
var radiusControl = 10
var radiusSmall = 7
var contentMaxUnits = 40
