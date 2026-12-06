import QtQuick
import org.kde.kirigami as Kirigami
import "CapsuleTokens.js" as Tokens

/*
 * The contract of a capsule style. Each style (Capsule*.qml) inherits from
 * here and only draws: CapsuleView.qml translates the C++ state into phase and
 * text, resolves the color, chooses the size and positions the style in the
 * window.
 *
 * Rules for every style:
 *  - Read `phase` (and the shortcuts below), never the state integer: only
 *    CapsuleView knows the numbers (check qml-enum).
 *  - Declare designWidth/designHeight: the capsule size at scale 1 (the
 *    implicitWidth/Height comes from there, in `unit`). It fits in 512 × 96:
 *    the window (560 × 144) minus the 24 px margin on each side. Shadow and
 *    glow may go past the capsule, but they must fade out within the margin:
 *    what reaches the window edge turns into a straight cut.
 *  - Animate the entrance and the exit through `shown` (the window goes away
 *    right after "hidden" in the daemon, but the Settings preview shows the
 *    exit), with the durations of `motion`: the same language of motion in the
 *    ten styles, at the Plasma animation speed.
 *  - Continuous animation only with `animating` (`live` and visible): the
 *    gallery thumbnails stay still, and a hidden capsule spends nothing.
 *  - Text never goes through MultiEffect or `layer`: with the capsule
 *    enlarged (Large size), the texture comes out blurry. Shadow and glow come
 *    from silhouettes (shapes without text) or from Kirigami.ShadowedRectangle.
 *  - A long message (an error) elides, it never stretches the capsule out of
 *    the window.
 *  - Nothing takes focus or mouse: the window is transparent to input, and
 *    the delivery's Ctrl+V has to reach the user's application.
 *  - It works on the software renderer (surr-snapshot and the package test):
 *    there MultiEffect draws nothing, and the style has to stay legible
 *    without it.
 *  - It has both versions, light and dark (`dark`), drawn: never the dark one
 *    inverted. What is common (states, solid body, text, shadow) comes from
 *    CapsuleTokens.js; the style's own color goes in a `s.dark ? a : b` pair.
 *    Text ≥ 4.5:1 over the body and state shapes ≥ 3:1, in both themes, over
 *    light and dark wallpaper (the body is opaque, or nearly).
 *  - Draw in `unit`: every measurement goes through px(), which returns whole
 *    pixels. The size comes from designWidth × designHeight (at scale 1).
 *    Enlarging the finished drawing (the old `scale`) left bars of 3, 2, 2,
 *    2 px and blurry text outside the Medium size; drawing at each size puts
 *    everything on the pixel grid.
 */
Item {
    id: style

    /// "hidden" | "preparing" | "recording" | "working" | "success" | "error" | "notice"
    property string phase: "hidden"
    /// The work of the "working" phase: "transcribing" | "loading" | "refining".
    property string work: ""
    /// The ready text ("Preparing…", "3.2 s", "Transcribing…", the message).
    property string label: ""
    /// Microphone level, from 0 to 1, while recording.
    property real level: 0
    /// Seconds since the recording began.
    property real seconds: 0
    /// The capsule color: the user's choice, or the style's, already in the
    /// theme (same hue, lightness that reads over the body: Tokens.adapt).
    property color accent: "#e05252"
    /// The state color, with the window's tone in the theme (CapsuleTokens.tone):
    /// recording and preparing are `accent`; transcribing and loading, the blue
    /// `info`; refining, the accent violet; done, turquoise; error, red;
    /// notice, amber.
    property color tone: accent
    /// Continuous animations allowed (the gallery turns them off on thumbnails).
    property bool live: true
    /// The capsule theme: dark (true) or light. CapsuleView resolves it: the
    /// system theme, or the one fixed in Capsule/theme.
    property bool dark: true
    /// The drawing scale: 0.85 (Small), 1 (Medium), 1.2 (Large); the gallery
    /// and the stage use others.
    property real unit: 1
    /// The capsule size at scale 1 (fits in 512 × 96).
    property int designWidth: 0
    property int designHeight: 0
    /// The durations of the motion table (CapsuleTokens.motion) at the Plasma
    /// animation speed: s.motion.fade, .rise, .pop, .morph, .level.
    readonly property var motion: Tokens.motionAt(Kirigami.Units.longDuration)

    implicitWidth: px(designWidth)
    implicitHeight: px(designHeight)

    /// A measurement of the drawing (in scale-1 px), at the current scale, in
    /// whole pixels. A measurement that is not zero never disappears.
    function px(v) {
        const r = Math.round(v * unit)
        return r === 0 && v !== 0 ? Math.sign(v) : r
    }
    /// An even height (at least 2), in pixels: a bar centered in a strip of
    /// even height is symmetric around the middle line.
    function even(v) {
        return Math.max(2, 2 * Math.round(v * unit / 2))
    }

    readonly property bool shown: phase !== "hidden"
    readonly property bool preparing: phase === "preparing"
    readonly property bool recording: phase === "recording"
    /// Microphone open: preparing or recording.
    readonly property bool listening: preparing || recording
    readonly property bool working: phase === "working"
    readonly property bool success: phase === "success"
    readonly property bool error: phase === "error"
    readonly property bool notice: phase === "notice"
    readonly property bool animating: live && shown
}
