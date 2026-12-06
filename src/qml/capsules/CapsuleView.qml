import QtQuick
import org.kde.ki18n
import "Styles.js" as Styles
import "CapsuleTokens.js" as Tokens

/*
 * The whole capsule, ready for anywhere: the daemon's window (Overlay.qml)
 * and the preview on the Capsule page of the Settings use this very same
 * item. What you see in the Settings is what appears on the screen.
 *
 * Here the C++ state (an integer) becomes phase, text and color, and the
 * chosen style only draws (contract in CapsuleStyle.qml). The states come as
 * an integer because the window is created in C++, with no property
 * context: the interface between the two layers stays minimal.
 */
Item {
    id: root

    // 0 Hidden · 1 Preparing · 2 Recording · 3 Transcribing · 4 Success · 5 Error · 6 LoadingModel · 7 Refining · 8 Notice
    property int state: 0
    property real level: 0.0
    property real seconds: 0.0
    property string message: ""

    // ---- Appearance: the Capsule/* keys of the surrrc -----------------------
    property string styleId: "classic"
    /// "" = the style's color; "system" = the Plasma accent color; "#rrggbb".
    property string colorChoice: ""
    /// The Plasma accent color (the C++ or the page supplies it).
    property color systemAccent: "#3daee9"
    /// "small" | "medium" | "large"
    property string sizeId: "medium"
    /// "bottom" | "top": which screen edge the capsule stays close to.
    property string placement: "bottom"
    /// Continuous animations (the gallery turns them off on still thumbnails).
    property bool live: true
    /// "auto" | "light" | "dark": the Capsule/theme key.
    property string themeChoice: "auto"
    /// Is the system theme dark? The C++ rereads it on every recording (like the
    /// accent color); the Capsule page supplies the window's, which is the same.
    property bool systemDark: true

    readonly property var styleInfo: Styles.find(styleId)
    readonly property real sizeScale: Styles.sizeScale(sizeId)
    /// The drawing scale: the size's. The gallery and the stage pass theirs,
    /// and the style draws at it in whole pixels (no `scale`).
    property real unit: sizeScale
    readonly property bool atTop: placement === "top"
    /// The capsule theme, resolved.
    readonly property bool dark: Tokens.isDark(themeChoice, systemDark)
    /// The size of the capsule window; the C++ reads it from here.
    readonly property int canvasWidth: Math.ceil(Styles.canvas.width * unit)
    readonly property int canvasHeight: Math.ceil(Styles.canvas.height * unit)
    /// From the capsule to the window edge on the screen side; the C++ subtracts
    /// this from the margin so the capsule is always at the same distance from the edge.
    readonly property int edgeInset: Math.round(Styles.canvas.pad * unit)
    /// The chosen color (the style's, Plasma's or "#rrggbb"), raw.
    readonly property color accent: Styles.accentFor(styleId, colorChoice, systemAccent)
    /// The same color in the capsule theme (same hue, lightness that reads
    /// over the body): it is the one the style draws with.
    readonly property color styleAccent: Tokens.adapt(accent, dark)
    /// The loaded style item (the tests and the gallery read its size).
    readonly property Item styleItem: loader.item as Item

    readonly property string phase: {
        if (state === 0) return "hidden"
        if (state === 1) return "preparing"
        if (state === 2) return "recording"
        if (state === 3 || state === 6 || state === 7) return "working"
        if (state === 4) return "success"
        if (state === 5) return "error"
        if (state === 8) return "notice"
        // A value QML does not know yet: hidden, never a half-finished drawing.
        return "hidden"
    }
    readonly property string work: {
        if (state === 6) return "loading"
        if (state === 7) return "refining"
        if (state === 3) return "transcribing"
        return ""
    }
    readonly property string label: {
        if (state === 1) return KI18n.i18n("Preparing…")
        if (state === 2) return KI18n.i18nc("@info:progress recording time, %1 is the number of seconds", "%1 s", seconds.toFixed(1))
        if (state === 3) return KI18n.i18n("Transcribing…")
        if (state === 4) return message !== "" ? message : KI18n.i18nc("@info:status dictation finished", "Done")
        if (state === 5) return message
        if (state === 6) return KI18n.i18n("Loading model…")
        if (state === 7) return KI18n.i18n("Refining…")
        if (state === 8) return message
        return ""
    }
    // The window's state tones, in the capsule theme; while recording, its color.
    readonly property color tone: Tokens.tone(state, dark, styleAccent)

    implicitWidth: canvasWidth
    implicitHeight: canvasHeight

    Loader {
        id: loader
        // No `scale`: the style draws at the chosen size (`unit`), in whole
        // pixels. Enlarging the finished drawing knocked everything off the grid.
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.atTop ? root.edgeInset : root.height - height - root.edgeInset
        source: Qt.resolvedUrl(root.styleInfo.file)

        onLoaded: {
            const s = item as CapsuleStyle
            if (!s) {
                console.warn("the capsule style does not inherit from CapsuleStyle:", source)
                return
            }
            s.phase = Qt.binding(() => root.phase)
            s.work = Qt.binding(() => root.work)
            s.label = Qt.binding(() => root.label)
            s.level = Qt.binding(() => root.level)
            s.seconds = Qt.binding(() => root.seconds)
            s.accent = Qt.binding(() => root.styleAccent)
            s.tone = Qt.binding(() => root.tone)
            s.live = Qt.binding(() => root.live)
            s.dark = Qt.binding(() => root.dark)
            s.unit = Qt.binding(() => root.unit)
        }
    }
}
