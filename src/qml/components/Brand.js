.pragma library

/*
 * Palette and measurements of the Settings window, in one place.
 *
 * The identity is that of the README banner (docs/assets/banner.svg): violet
 * #7c5cff → turquoise #1fd1c1, coral #ff6b7a in the waves, icon in a rounded
 * violet square. Each color has a light/dark pair, and the system theme
 * chooses: `dark` comes from isDark(Kirigami.Theme.backgroundColor) in each
 * component. A JS library, and not a QML singleton, because the qmllint in
 * verificar.sh runs over the sources without the build path (an `import surr`
 * would not resolve) — and dynamic scoping would break the component outside
 * the window, as in the GrowingTextArea test.
 *
 * Contrasts (WCAG 2.2) measured by tools/design/tokens.py on every surface
 * where the pair appears: text ≥ 4.5:1 (the tertiary too), components and
 * field borders ≥ 3:1, text over a fill ≥ 4.5:1. Values derived in OKLCH
 * (same hue, only the lightness adjusted) and stored in hex; the reason for
 * each choice is in docs/design/SISTEMA-VISUAL.md.
 */

// ---- Brand ---------------------------------------------------------------
var violet = "#7c5cff"
var violetSoft = "#a48bff"
var violetDeep = "#5a3df0"
var orchid = "#b57cff"
var teal = "#1fd1c1"

// A pair of colors (light → dark of the gradient) per page, by index in the
// side list (Settings.qml). All come from the banner's spectrum; no page
// repeats its neighbor. Since 0.4 the Capsule takes index 3, and the list
// has 11 pages for 10 pairs: App (10) goes back to the brand violet, which
// is surr's own color (decision recorded in the visual refinement plan).
// Some places use a fixed pair, by index: Dictation uses 4 and 2;
// Transcription, 0, 5 and 1; the History error, 2; Models, 1.
var hues = [
    ["#a48bff", "#5a3df0"], // 0 Transcription — violet
    ["#3fd8c8", "#0e8f9e"], // 1 Local models — turquoise
    ["#ff8a96", "#e0405a"], // 2 Dictation — coral
    ["#ffc56b", "#e8840c"], // 3 Capsule — amber
    ["#e08bff", "#9437e6"], // 4 Vocabulary — orchid
    ["#7cc4ff", "#2f6ff0"], // 5 Post-processing — blue
    ["#5eead4", "#7c5cff"], // 6 History — turquoise → violet
    ["#ff9ec4", "#d6407e"], // 7 File — pink
    ["#8ee6a8", "#1f9e74"], // 8 Audio — green
    ["#c4b5fd", "#6d5bd0"]  // 9 Pasting — lavender (10 App goes back to 0)
]

function hue(index) {
    var i = index < 0 ? 0 : index
    return hues[i % hues.length]
}

/// The color of the wave bar at position t (0–1): coral → orchid → turquoise,
/// the gradient of the capsule's bars in the banner.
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

// ---- Utilities -----------------------------------------------------------
/// "#rrggbb" + opacity (0–1) → "#aarrggbb", QML's color format with alpha.
function alpha(hex, opacity) {
    var a = Math.round(Math.max(0, Math.min(1, opacity)) * 255).toString(16)
    return "#" + (a.length < 2 ? "0" + a : a) + hex.substring(1)
}

/// Dark when the relative luminance of the system background is below the midpoint.
function isDark(color) {
    return (0.2126 * color.r + 0.7152 * color.g + 0.0722 * color.b) < 0.5
}

// ---- Surfaces --------------------------------------------------------------
function windowBg(d) { return d ? "#121120" : "#f6f5fb" }
function sidebarBg(d) { return d ? "#0d0c18" : "#eeecf6" }
function card(d) { return d ? "#1a1929" : "#ffffff" }
function cardHover(d) { return d ? "#201f31" : "#fbfaff" }
/// Background of the field, track and segmented control: one step below the card.
function inset(d) { return d ? "#131222" : "#f3f2f9" }
function raised(d) { return d ? "#2a2840" : "#ffffff" }
function border(d) { return d ? alpha("#ffffff", 0.09) : alpha("#1b1640", 0.09) }
function borderStrong(d) { return d ? alpha("#ffffff", 0.18) : alpha("#1b1640", 0.20) }
/// Field border and component outline (field, radio, switch when
/// off): 3:1 against the card and against the inset (WCAG 1.4.11). Measured:
/// dark 3.16:1 and 3.15:1; light 3.35:1 and 3.27:1 (before 2.0:1 and 1.8:1).
function fieldBorder(d) { return d ? alpha("#ffffff", 0.35) : alpha("#1b1640", 0.50) }
/// The same outline under the mouse: one step above rest. (Before, hover
/// used borderStrong, weaker than fieldBorder: the border weakened
/// when the mouse arrived.) 5.5:1 on the card, in both themes.
function fieldBorderHover(d) { return d ? alpha("#ffffff", 0.52) : alpha("#1b1640", 0.66) }
/// The track of the switch when off (the 3:1 outline comes from fieldBorder).
function trackOff(d) { return d ? "#3a3852" : "#d6d3e4" }
function divider(d) { return d ? alpha("#ffffff", 0.07) : alpha("#1b1640", 0.07) }
function hover(d) { return d ? alpha("#ffffff", 0.06) : alpha("#1b1640", 0.05) }
function pressed(d) { return d ? alpha("#ffffff", 0.10) : alpha("#1b1640", 0.09) }
/// Shadow of a small control (slider handle, segmented item): a single
/// layer, in the same ink as the elevation scale (never pure black).
function shadow(d) { return d ? alpha("#05040c", 0.42) : alpha("#2a2060", 0.10) }
function shadowStrong(d) { return d ? alpha("#05040c", 0.60) : alpha("#2a2060", 0.20) }
function scrim(d) { return d ? alpha("#05040c", 0.62) : alpha("#1b1640", 0.30) }

// ---- Text -----------------------------------------------------------------
function text(d) { return d ? "#f1effa" : "#1b1830" }
function text2(d) { return d ? "#aaa5c3" : "#5c5873" }
/// The third step: sidebar section titles, empty field hint,
/// supporting icons. It is text that gets read, so it also has 4.5:1 on every
/// surface (worst case: dark 4.9:1 on the card; light 4.55:1 on the
/// sidebar). Before it sat between 2.96:1 and 4.42:1.
function text3(d) { return d ? "#8a85a0" : "#6b697e" }

// ---- Accent and states ------------------------------------------------------
function accent(d) { return d ? "#a48bff" : "#5b3df0" }
/// Fill of the main button: the white text on top asks for 4.5:1
/// (dark 4.71:1; before #7c5cff, 4.35:1).
function accentFill(d) { return d ? "#7656f8" : "#6246ea" }
function accentSoft(d) { return d ? alpha("#7c5cff", 0.20) : alpha("#6246ea", 0.10) }
function accentGlow(d) { return d ? alpha("#7c5cff", 0.45) : alpha("#6246ea", 0.30) }
var onAccent = "#ffffff"

function success(d) { return d ? "#3fd8c8" : "#0b7a6f" }
function successSoft(d) { return d ? alpha("#3fd8c8", 0.14) : alpha("#0b7a6f", 0.10) }
function warning(d) { return d ? "#ffc857" : "#8a5a00" }
function warningSoft(d) { return d ? alpha("#ffc857", 0.14) : alpha("#c98a00", 0.12) }
function danger(d) { return d ? "#ff7a88" : "#c0283c" }
/// Fill of the danger button: white on top at 4.74:1 in dark
/// (before #e5485c, 3.88:1).
function dangerFill(d) { return d ? "#d4364d" : "#d4364a" }
function dangerSoft(d) { return d ? alpha("#ff6b7a", 0.14) : alpha("#d4364a", 0.09) }

/// Working (the capsule transcribing or loading): the blue of the History
/// family. 7.0:1 on the dark card, 5.7:1 on light.
function info(d) { return d ? "#60aaf3" : "#2663c9" }

/// Color and background of a named tone (chips, notices, buttons).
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

// ---- Elevation --------------------------------------------------------------
// A single light, from above: every shadow falls downward, never sideways. Each
// step has two layers, the contact one (short, tight, darker) and the
// ambient one (wide, soft), in the text color (near-black violet), never
// gray. In dark the shadow is barely visible: the step also rises through the
// surface color and a line of light on top (sheen). Drawing: Elevation.qml.
//   flat     — nothing; separated by the border (rows, fields, chips)
//   card     — page cards
//   floating — action bar, menus, hints, notices
//   overlay  — dialogs
//   window   — the shadow of the window itself, drawn by KWin
//              (WindowShadow.h repeats the numbers; WindowShadowTest
//              checks). The ambient goes to 56 px, the reach of Breeze's
//              shadow on the other windows, measured in nested KWin on
//              2026-12-02: at 30 px the window looked stuck to the background.
// [y, size] of the contact layer and the ambient one; light and dark alpha.
var elevations = {
    flat: null,
    card: { contact: [1, 3], ambient: [4, 14], alpha: [0.07, 0.05], alphaDark: [0.34, 0.22] },
    floating: { contact: [2, 6], ambient: [8, 24], alpha: [0.10, 0.09], alphaDark: [0.40, 0.30] },
    overlay: { contact: [4, 10], ambient: [16, 40], alpha: [0.14, 0.12], alphaDark: [0.48, 0.38] },
    window: { contact: [2, 8], ambient: [10, 56], alpha: [0.16, 0.25], alphaDark: [0.50, 0.34] }
}
/// The shadow color (with alpha) of the step, "contact" or "ambient" layer.
function shadowTint(level, layer, d) {
    var e = elevations[level]
    if (!e) {
        return "transparent"
    }
    var a = (d ? e.alphaDark : e.alpha)[layer === "contact" ? 0 : 1]
    return d ? alpha("#05040c", a) : alpha("#2a2060", a)
}
/// [y, size] of the step's layer.
function shadowShape(level, layer) {
    var e = elevations[level]
    return e ? (layer === "contact" ? e.contact : e.ambient) : [0, 0]
}
/// The line of light on top of an elevated surface, in dark (in light,
/// the shadow already conveys the height).
function sheen(d) { return d ? alpha("#ffffff", 0.07) : alpha("#ffffff", 0) }
// ---- Typography ---------------------------------------------------------------
// Few sizes, all relative to the system font: whoever enlarges the Plasma
// font enlarges the whole window. Below the body, the theme's small font;
// above, a major-third scale (×1.25 per step: 1.25, 1.55 and
// 1.9 are 1.25¹, 1.25² and 1.25³ rounded).
/// × small font: the group labels of the sidebar, in caps.
var typeOverline = 0.92
/// × body font: the title of a dialog and of an empty state.
var typeHeading = 1.25
/// × body font: the app name (sidebar and App page), with
/// the tight spacing the name asks for at this size.
var typeDisplay = 1.55
var displayLetterSpacing = -0.6
/// × body font: the page title.
var typeTitle = 1.9
/// Digits of the same width (OpenType "tnum"), so a number that changes on
/// screen (progress, volume, step, clock) does not make the text jiggle.
var tabular = { "tnum": 1 }

/*
 * Typographic line breaking, for a phrase that wraps (page subtitle, row
 * and card description): the last word never ends up alone on the last
 * line, and a one-letter word (such as the Portuguese o, a, e, é) does not
 * end the line, it goes together with the next. It only swaps spaces for
 * non-breaking spaces (U+00A0); the text and the width are the same. During
 * the refinement, "lugar." ended up alone in the Capsule subtitle at
 * 980×700, "coloridas." in the gallery, and "Escolha o" ended the line at
 * 760×520 (the "fresh eyes" review).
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

// ---- Control parts -------------------------------------------------------
/// The minimum contrast of the row icon over its tinted little square
/// (RowText): the component one in light, higher in dark, where WCAG 2's
/// ratio overstates dark color on a dark background.
var rowIconContrast = { light: 3.0, dark: 4.5 }
/// The empty track of the progress bar and the slider.
function track(d) { return d ? "#2e2c44" : "#e2dfee" }
/// The knob of the switch and the slider, and its short shadow.
var knob = "#ffffff"
var knobShadow = alpha("#140a33", 0.35)
/// The glow that runs along the progress bar.
var shimmer = alpha("#ffffff", 0.5)
/// The state layer of the solid button (hover lightens, press darkens) and
/// the line of light on top of it.
var fillHover = alpha("#ffffff", 0.12)
var fillPressed = alpha("#000000", 0.14)
var fillSheen = alpha("#ffffff", 0.28)
/// The window close button, under the mouse and pressed.
function closeFill(down) { return down ? "#c42b3c" : "#e0455a" }
/// The muted icon square (model not yet downloaded): the gradient pair.
function mutedHue(d) { return d ? ["#3a3852", "#2a2840"] : ["#e4e1ef", "#d2cee3"] }
/// The drawn shortcut key: the base (the thickness), the face (top to
/// bottom) and the border.
function keycapBase(d) { return d ? "#07060f" : "#c4bfda" }
function keycapFace(d) { return d ? ["#38355a", "#29273f"] : ["#ffffff", "#f0eef8"] }
function keycapBorder(d) { return d ? alpha("#ffffff", 0.16) : alpha("#1b1640", 0.14) }
/// The outline of the color swatch, which shows over any swatch color.
function swatchRing(d) { return alpha(d ? "#ffffff" : "#1b1640", 0.16) }
/// The gleam of the "Automatic" swatch.
var swatchGleam = alpha("#ffffff", 0.55)
/// The rainbow of the "Custom" swatch (any color), around the disc.
var rainbow = ["#ff5f6d", "#ffc857", "#4cd964", "#1fd1c1", "#4f8cff", "#b57cff", "#ff5f6d"]
/// The picker handle: white ring and a dark line outside, which
/// show over any color of the plane.
var handleRing = "#ffffff"
var handleRingOuter = alpha("#000000", 0.35)

// ---- The capsule preview scene ----------------------------------------------
/// The wallpaper of the stage and of the gallery thumbnails: the same as the
/// lab's (tools/capsulas), so the preview and the proof see the same scene.
function wallpaper(light) {
    return light ? { from: "#dfe6f3", to: "#f6efe7", blobA: "#9b8cff", blobB: "#5fe0cf", strength: 0.38 }
                 : { from: "#241b3a", to: "#0f1d33", blobA: "#7c5cff", blobB: "#1fd1c1", strength: 0.42 }
}
/// The fake panel under the stage: the glass, the "apps" (Breeze colors)
/// and the clock.
function stagePanel(light) { return light ? alpha("#ffffff", 0.62) : alpha("#0a0a17", 0.62) }
var stageApps = ["#7c5cff", "#3daee9", "#f67400", "#27ae60", "#da4453"]
function stageInk(light) { return light ? "#3a3650" : "#d9d5ea" }

/// The light border of a color square (the mark, each page's icon, the empty
/// state), in both themes: light from above, 1 px inside the border, that
/// fades out by the middle. Stronger than the sheen because it sits over
/// saturated color. (Before it was a white border at 25–28 % at the edge,
/// which blended with the outside background and became a grayish ring.)
var markSheen = alpha("#ffffff", 0.45)

// ---- Motion -------------------------------------------------------------------
// A single table, in multiples of Kirigami's units (which follow the
// animation speed chosen in Plasma; zero turns everything off):
//   micro    — hover, pressed, focus: Kirigami.Units.shortDuration
//   state    — state, color, border changes: Kirigami.Units.longDuration
//   move     — something that moves or changes size: longDuration × 1.5
//   ambient  — wallpaper change, page change: longDuration × 2
// Screen exit and entry use Easing.OutCubic; only what "lands" (badge,
// checkmark) uses Easing.OutBack.
var motionMove = 1.5
var motionAmbient = 2

// ---- Measurements ----------------------------------------------------------
// In multiples of Kirigami's gridUnit (which follows the system font), so
// the window grows along when the user enlarges the font.
var radiusCard = 14
var radiusControl = 10
var radiusSmall = 7
var contentMaxUnits = 40
