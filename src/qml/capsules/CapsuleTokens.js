.pragma library
.import "../components/Brand.js" as Brand

/*
 * The capsule colors in both themes, in one place. Every style reads from here
 * what is common (states, solid body, text, shadow, the chosen color in the
 * theme); what is only its own (the Aurora's glass, the Terminal's phosphor)
 * stays in its own file, always as a `s.dark ? dark : light` pair.
 *
 * Rules (docs/design/VISUAL-SYSTEM.md, "The capsule"):
 *  - The light capsule is drawn, never the dark one inverted.
 *  - The body is opaque (or nearly): the text contrast does not depend on the
 *    wallpaper. Text ≥ 4.5:1 over the body; dot, bars and badge ≥ 3:1.
 *  - The state tones are the window's (Brand.js): error, done, notice and
 *    refining have the same light/dark pair as the window's chips and notices,
 *    and working is `info`. Recording is the capsule's color.
 *  - The state never depends on color alone: each phase has its own text and shape.
 *  - The shadow tells a single light, from above, in two tinted layers (contact
 *    and ambient); in software it does not exist, and the border is enough to
 *    separate.
 *
 * A JS library (not a singleton) for the same reason as Brand.js: qmllint and
 * the tests read the sources without the build path.
 */

// ---- Theme ------------------------------------------------------------------
/// The choices of the Capsule/theme key, in the order of the Capsule page.
/// The names are user-visible: see the note on ki18n() in Styles.js.
function ki18n(text) { return text }
var themes = [
    { id: "auto", name: ki18n("Automatic") },
    { id: "light", name: ki18n("Light") },
    { id: "dark", name: ki18n("Dark") }
]

/// The capsule theme: fixed by the user, or the system's ("auto", and any
/// unknown value from a hand-edited surrrc).
function isDark(choice, systemDark) {
    if (choice === "light") {
        return false
    }
    if (choice === "dark") {
        return true
    }
    return systemDark
}

// ---- Solid body (Classic, Minimal, Island, Wave, Spectrum…) -----------------
// Dark: the usual pill. Light: nearly white with a thread of violet, like the
// window's light surfaces; the border is what separates it from a white
// wallpaper when there is no shadow (software renderer).
function body(d) { return d ? "#212126" : "#fbfaff" }
/// The border already mixed with the body (opaque): translucent, it would let
/// the wallpaper leak into a ring on the smoothed edge.
function edge(d) { return d ? "#39393e" : "#d6d3e3" }
/// The highlight line on top, inside the border: in the dark theme it is what
/// says "this is above"; in the light theme, the shadow already says it.
function sheen(d) { return d ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(1, 1, 1, 0) }
/// Main text (over the body: dark 14.3:1; light 16.6:1).
function ink(d) { return d ? "#f2f2f4" : Brand.text(false) }
/// Secondary text (secondary time, small labels): dark 7.7:1; light 6.5:1.
function inkSoft(d) { return d ? "#b3b2bd" : Brand.text2(false) }
/// The error message text (dark 9.5:1; light 5.6:1).
function inkError(d) { return d ? "#ffb4b4" : Brand.danger(false) }
/// The notice text, when the style tints it (dark 12.7:1; light 5.7:1).
function inkNotice(d) { return d ? "#ffe2a6" : Brand.warning(false) }
/// Dimmed track (a still bar, a meter background).
function track(d) { return d ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0.106, 0.086, 0.251, 0.12) }

// ---- Shadow -----------------------------------------------------------------
// [y, size, alpha] of the contact and the ambient layers. They fit in the
// 24 px margin of the capsule window: y + size ≤ 22.
var shadowContact = { dark: [2, 4, 0.50], light: [1, 3, 0.16] }
var shadowAmbient = { dark: [5, 16, 0.34], light: [6, 16, 0.14] }
/// The shadow color: nearly black violet, never gray.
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

// ---- Motion ------------------------------------------------------------------
// A single language for the ten styles: the capsule appears, changes phase and
// goes away like an object, at the same rhythm, whatever the style. Before,
// each one had its own (120 to 180 ms to appear, 160 to 320 ms for the body to
// grow). In milliseconds:
//   fade  — opacity when appearing and disappearing; text or icon that swaps (OutCubic)
//   rise  — rising when appearing, text that slides (OutCubic)
//   pop   — the body grows when appearing, a badge that lands (OutBack, popOvershoot)
//   morph — width and position between phases (OutCubic)
//   level — the bars following the microphone level (OutQuad)
// Exceptions that are the style's identity, and so they stay: the Island's
// spring (it stretches and shrinks), the Terminal's tube that turns on and the
// Neon's blink; their timings also come from here.
// The values are those of the Plasma's default speed; the style uses
// `s.motion`, which is motionAt(Kirigami.Units.longDuration).
var motion = { fade: 170, rise: 240, pop: 260, morph: 300, level: 90 }
var popOvershoot = 1.3

/// The table at the Plasma animation speed: Kirigami's longDuration is 200 ms
/// at the default, grows when slow and is zero with animations turned off
/// (then the capsule changes phase without a transition).
function motionAt(longDuration) {
    var out = {}
    for (var key in motion) {
        out[key] = Math.round(motion[key] * longDuration / 200)
    }
    return out
}

// ---- States -----------------------------------------------------------------
/// The state color (the integer of OverlayController::State): recording and
/// preparing are the capsule's color; the rest, the window's tones.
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
 * "Done" is the window's turquoise (`Brand.success`, hue 184° in OKLCH). On a
 * capsule of the same color family, done and recording would come out equal:
 * the Neon's cyan is 25° from it, the palette's Turquoise 0°, and out of the
 * corner of the eye only the icon would tell the two apart (the 0.7 "fresh
 * eyes" review). So done goes to the turquoise's sibling green: the same
 * lightness and the same chroma as each theme's `success`, in the hue of the
 * earlier green (#4caf72, 154°); 9.0:1 over the dark body and 5.0:1 over the
 * light one. A color with no chroma (the White) is never confused with anything.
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
 * The notice in the light theme. The window's amber (`Brand.warning`, #8a5a00)
 * is a text tone, 5.7:1 over white; on a large shape (the Orb's sphere, the
 * Neon's tube, the Aurora's ring) it turns into bronze, nearly brown (the 0.7
 * "fresh eyes" review). The shape only needs the capsule's floor (3.2:1): the
 * same hue (75° in OKLCH) with more light is real amber, and the sign on top
 * goes in dark ink (5.5:1), as in the dark theme and as on every warning
 * plate. The notice text stays in the text tone (`inkNotice`).
 */
function notice(d) { return d ? Brand.warning(true) : "#be8104" }

/*
 * The color of a sign (✓, !, i) drawn over a badge painted with the state
 * tone: dark ink or white, whichever reads better over it. In the dark theme
 * the tones are light and white on top does not read (1.8:1 on the done
 * turquoise, 1.5:1 on the notice amber): the ink goes (from 6.6:1 to 11.8:1).
 * In the light theme the tones are dark and white reads (≥ 5.0:1), except on
 * the notice amber, too light for it (3.3:1): there the ink, at 5.5:1. With no
 * tone, each theme's rule.
 */
var signInk = "#16141f"
function onTone(d, tone) {
    if (tone === undefined) {
        return d ? signInk : "#ffffff"
    }
    var l = luminance(toRgb(tone))
    return contrast(l, luminance(toRgb(signInk))) > contrast(l, 1) ? signInk : "#ffffff"
}
/// Is the sign over the tone the dark ink (and not white)?
function signIsInk(d, tone) { return onTone(d, tone) === signInk }

// ---- The chosen color, in the theme --------------------------------------------
/// Minimum contrast of the capsule color over the body (dot and bars are
/// shapes: 3:1, with some margin).
var accentContrast = 3.2

/*
 * The color with the same hue and chroma (OKLCH), with the lightness moved
 * only as much as needed to have `ratio` over `background`: lightening
 * (`lighten`) or darkening. If it already passes, it comes out unchanged. It
 * serves for a translucent body, where the background is the glass already
 * composited over the least favorable wallpaper (Minimal, Glass), and for a
 * panel with its own color (Terminal).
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
 * The capsule color in the theme: the same hue, with the lightness (OKLCH)
 * moved only as much as needed to have `accentContrast` over the body. In the
 * dark theme, the catalog colors already pass and come out unchanged; in the
 * light theme, the bright ones (amber, turquoise, the Terminal's green) darken
 * until they read over white.
 *
 * A color with no chroma is the limit case: the White over the light capsule
 * becomes graphite (the text tone, a little lighter), a black chosen in the
 * dark theme becomes light gray. A gray halfway would be a "dull" color, not a
 * choice.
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

// ---- Color: conversions (sRGB ↔ OKLab, WCAG) -----------------------------------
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

/// Relative luminance (WCAG 2.2).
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

/// OKLCH → sRGB; outside the gamut, the chroma shrinks (the hue and the
/// lightness stay), as CSS does.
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
