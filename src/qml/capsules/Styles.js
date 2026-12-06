.pragma library

/*
 * The capsule catalog, in one place: the real capsule (CapsuleView.qml, inside
 * the daemon's window) and the Capsule page of the Settings read from here.
 *
 * An unknown style (a hand-edited surrrc, a style that one day goes away)
 * falls back to the Classic, which is the capsule as it has always been,
 * never to an empty capsule.
 * `accent` is the style's color when the user does not choose another.
 *
 * Names and descriptions are user-visible, but a library script cannot reach
 * the KI18n singleton. So they stay plain English here, marked with ki18n()
 * (a no-op that only lets tools/i18n/extract.sh find the strings), and the
 * place that shows them translates the value: KI18n.i18n(entry.name).
 */
function ki18n(text) { return text }

var styles = [
    { id: "classic", name: ki18n("Classic"), file: "CapsuleClassic.qml", accent: "#e05252",
      description: ki18n("The one you have always had: a dark pill, a pulsing dot and level bars.") },
    { id: "aurora", name: ki18n("Aurora"), file: "CapsuleAurora.qml", accent: "#b57cff",
      description: ki18n("The face of surr: a gradient border that turns, a glow and colorful waves.") },
    { id: "island", name: ki18n("Island"), file: "CapsuleIsland.qml", accent: "#ff453a",
      description: ki18n("Black and compact: it stretches and shrinks to fit what it has to say.") },
    { id: "wave", name: ki18n("Wave"), file: "CapsuleWave.qml", accent: "#7c9cff",
      description: ki18n("Overlapping waves that breathe with your voice.") },
    { id: "orb", name: ki18n("Orb"), file: "CapsuleOrb.qml", accent: "#8b5cf6",
      description: ki18n("A sphere of light that pulses while you speak.") },
    { id: "minimal", name: ki18n("Minimal"), file: "CapsuleMinimal.qml", accent: "#e05252",
      description: ki18n("Only the essentials: a dot and the time, almost invisible.") },
    { id: "neon", name: ki18n("Neon"), file: "CapsuleNeon.qml", accent: "#00e5ff",
      description: ki18n("A neon tube and mirrored bars that glow in the dark.") },
    { id: "glass", name: ki18n("Light glass"), file: "CapsuleGlass.qml", accent: "#6246ea",
      description: ki18n("Light and frosted, made for light wallpapers.") },
    { id: "terminal", name: ki18n("Terminal"), file: "CapsuleTerminal.qml", accent: "#33ff66",
      description: ki18n("Green phosphor, typewriter lettering and a blinking cursor.") },
    { id: "spectrum", name: ki18n("Spectrum"), file: "CapsuleSpectrum.qml", accent: "#ff6b7a",
      description: ki18n("A wide spectrum analyzer, in a mirrored rainbow.") }
]

/// The style by id; an unknown one becomes the Classic.
// Ids up to 0.9, still found in the surrrc of existing installs and in
// scripts that pass --capsule-style. Settings::capsuleStyle() and the 0.10
// migration translate them too; this keeps any leftover working.
var legacyIds = {
    classica: "classic", ilha: "island", onda: "wave", orbe: "orb",
    minima: "minimal", vidro: "glass", espectro: "spectrum"
}

function find(id) {
    if (legacyIds.hasOwnProperty(id)) {
        id = legacyIds[id]
    }
    for (var i = 0; i < styles.length; ++i) {
        if (styles[i].id === id) {
            return styles[i]
        }
    }
    return styles[0]
}

/*
 * The capsule window has a fixed size (per chosen size): every style fits in
 * it, with room for shadow and glow. It is transparent and takes no clicks,
 * so the extra room gets in no one's way.
 *
 * `pad` is the distance between the capsule and the window's edge on the side
 * of the screen edge: it is the space that glow and shadow have to fade out
 * without hitting the window's edge, where they would turn into a straight
 * cut. The C++ moves the window closer to the screen edge by the same amount,
 * and the capsule stays exactly where it always was.
 * A style fits in (width − 2·pad) × (height − 2·pad).
 */
var canvas = { width: 560, height: 144, pad: 24 }

var sizes = [
    { id: "small", name: ki18n("Small"), scale: 0.85 },
    { id: "medium", name: ki18n("Medium"), scale: 1.0 },
    { id: "large", name: ki18n("Large"), scale: 1.2 }
]

function sizeScale(id) {
    for (var i = 0; i < sizes.length; ++i) {
        if (sizes[i].id === id) {
            return sizes[i].scale
        }
    }
    return 1.0
}

var placements = [
    { id: "bottom", name: ki18n("Bottom") },
    { id: "top", name: ki18n("Top") }
]

/// Ready-made colors (the first is the red it has always been).
var swatches = [
    { name: ki18n("Red"), color: "#e05252" },
    { name: ki18n("Coral"), color: "#ff6b7a" },
    { name: ki18n("Orange"), color: "#ff9f43" },
    { name: ki18n("Amber"), color: "#ffc857" },
    { name: ki18n("Green"), color: "#4caf72" },
    { name: ki18n("Turquoise"), color: "#1fd1c1" },
    { name: ki18n("Blue"), color: "#4f8cff" },
    { name: ki18n("Violet"), color: "#7c5cff" },
    { name: ki18n("Pink"), color: "#ff5fa2" },
    { name: ki18n("White"), color: "#f2f2f4" }
]

/// A valid "#rrggbb"? (the surrrc may have been edited by hand)
function isHex(text) {
    return /^#[0-9a-fA-F]{6}$/.test(String(text))
}

/*
 * The capsule color: "" is the style's, "system" is the Plasma accent color
 * and "#rrggbb" is the chosen one. Anything else becomes the style's.
 */
function accentFor(styleId, choice, systemAccent) {
    if (choice === "system") {
        return systemAccent
    }
    if (isHex(choice)) {
        return choice
    }
    return find(styleId).accent
}

/// Mixes two "#rrggbb" colors (t from 0 to 1), for computed gradients.
function mix(a, b, t) {
    var ca = parse(a)
    var cb = parse(b)
    var k = Math.max(0, Math.min(1, t))
    var out = "#"
    for (var i = 0; i < 3; ++i) {
        var v = Math.round(ca[i] + (cb[i] - ca[i]) * k).toString(16)
        out += v.length < 2 ? "0" + v : v
    }
    return out
}

function parse(hex) {
    var h = String(hex)
    if (h.length === 9) {
        h = "#" + h.substring(3) // #aarrggbb → #rrggbb
    }
    return [parseInt(h.substring(1, 3), 16), parseInt(h.substring(3, 5), 16), parseInt(h.substring(5, 7), 16)]
}
