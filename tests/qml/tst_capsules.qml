/*
 * The capsule and its styles (src/qml/capsules):
 *   - every style in the catalog loads, inherits the contract and goes through
 *     every phase without any QML warning, with text visible in every phase
 *     and fitting in the window;
 *   - the C++ state becomes the right phase (the same integer as the enum);
 *   - an unknown style (hand-edited surrrc) becomes Classic, and a legacy
 *     (Portuguese) style id still resolves to its English one;
 *   - the color: the style's, the Plasma one ("system") or "#rrggbb"; garbage
 *     becomes the style's;
 *   - the window grows with the size, and the margin grows with it;
 *   - paused (gallery thumbnail), the capsule does not animate;
 *   - the theme: automatic follows the system, light and dark pin it; the
 *     style receives the resolved theme;
 *   - the color in the theme: same hue, 3.2:1 over the body in both themes; in
 *     dark the catalog colors come out unchanged; White on light becomes
 *     graphite;
 *   - the state tones are the window's (Brand.js), in both themes.
 * Each case turns red if the corresponding behavior goes away.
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
        name: "Capsules"
        when: windowShown

        // The CapsuleView phases, by the OverlayController::State integer.
        readonly property var phases: ["hidden", "preparing", "recording", "working", "success",
                                       "error", "working", "working", "notice"]
        readonly property var messages: ["", "", "", "", "Done", "Groq rejected the API key.", "", "",
                                         "No speech detected"]

        function init() {
            failOnWarning(/./)
            capsule.styleId = "classic"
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

        // WCAG contrast computed here, without using the code under test.
        function lum(c) {
            const f = v => v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
            return 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b)
        }
        function ratio(a, b) {
            const la = lum(Qt.color(a))
            const lb = lum(Qt.color(b))
            return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05)
        }

        function test_everyStyleInEveryPhase_data() {
            return Styles.styles.map(s => ({ tag: s.id, id: s.id, file: s.file }))
        }

        function test_everyStyleInEveryPhase(row) {
            capsule.styleId = row.id
            const item = capsule.styleItem
            verify(item, "the style loaded")
            verify(String(item).startsWith(row.file.replace(".qml", "")), "loaded " + String(item))
            verify(item.implicitWidth > 0 && item.implicitWidth <= Styles.canvas.width - 2 * Styles.canvas.pad,
                   "width " + item.implicitWidth)
            verify(item.implicitHeight > 0 && item.implicitHeight <= Styles.canvas.height - 2 * Styles.canvas.pad,
                   "height " + item.implicitHeight)
            for (let state = 0; state < phases.length; ++state) {
                capsule.message = messages[state]
                capsule.state = state
                compare(item.phase, phases[state], "phase of state " + state)
                compare(item.shown, state !== 0)
                if (state !== 0) {
                    verify(item.label !== "", "text in state " + state)
                }
                wait(30)
            }
            capsule.state = 0
        }

        function test_workSaysWhichOne() {
            capsule.state = 3
            compare(capsule.work, "transcribing")
            capsule.state = 6
            compare(capsule.work, "loading")
            compare(capsule.label, "Loading model…")
            capsule.state = 7
            compare(capsule.work, "refining")
        }

        function test_unknownStyleBecomesClassic() {
            capsule.styleId = "does-not-exist"
            compare(capsule.styleInfo.id, "classic")
            verify(String(capsule.styleItem).startsWith("CapsuleClassic"))
        }

        function test_legacyStyleIdStillResolves() {
            // surrrc files written before 0.10 stored Portuguese style ids.
            compare(Styles.find("ilha").id, "island")
            compare(Styles.find("classica").id, "classic")
            capsule.styleId = "ilha"
            compare(capsule.styleInfo.id, "island")
            verify(String(capsule.styleItem).startsWith("CapsuleIsland"))
        }

        function test_capsuleColor() {
            capsule.styleId = "aurora"
            compare(capsule.accent, Qt.color(Styles.find("aurora").accent), "the style's")
            capsule.colorChoice = "system"
            compare(capsule.accent, Qt.color("#3daee9"), "the Plasma one")
            capsule.colorChoice = "#1FD1C1"
            compare(capsule.accent, Qt.color("#1fd1c1"), "the chosen one")
            capsule.colorChoice = "garbage"
            compare(capsule.accent, Qt.color(Styles.find("aurora").accent), "garbage becomes the style's")
            // While recording, the state color is the capsule's; on error, the error one.
            capsule.colorChoice = "#1fd1c1"
            capsule.state = 2
            compare(capsule.tone, Qt.color("#1fd1c1"))
            capsule.state = 5
            compare(capsule.tone, Qt.color(Brand.danger(capsule.dark)))
        }

        function test_capsuleTheme() {
            capsule.state = 2
            capsule.systemDark = false
            verify(!capsule.dark, "automatic follows the light system")
            verify(!capsule.styleItem.dark, "the style receives the theme")
            capsule.systemDark = true
            verify(capsule.dark, "automatic follows the dark system")
            verify(capsule.styleItem.dark)
            capsule.themeChoice = "light"
            verify(!capsule.dark, "light pinned, with a dark system")
            capsule.systemDark = false
            capsule.themeChoice = "dark"
            verify(capsule.dark, "dark pinned, with a light system")
            capsule.themeChoice = "garbage"
            verify(!capsule.dark, "unknown value follows the system")
        }

        function test_colorInTheme_data() {
            const rows = Styles.swatches.map(w => ({ tag: w.name, color: w.color }))
            for (const st of Styles.styles) {
                rows.push({ tag: "style " + st.id, color: st.accent })
            }
            rows.push({ tag: "Plasma accent", color: "#3daee9" })
            rows.push({ tag: "too dark", color: "#1d1440" })
            return rows
        }

        function test_colorInTheme(row) {
            capsule.colorChoice = row.color
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                const shown = capsule.styleAccent
                const r = ratio(shown, Tokens.body(dark))
                verify(r >= 3.2 - 0.01, (dark ? "dark" : "light") + ": " + shown + " a " + r.toFixed(2) + ":1")
                const before = Tokens.rgbToOklch(Tokens.toRgb(row.color))
                const after = Tokens.rgbToOklch(Tokens.toRgb(String(shown)))
                if (before[1] >= 0.03) {
                    let dh = Math.abs(before[2] - after[2]) * 180 / Math.PI
                    dh = Math.min(dh, 360 - dh)
                    verify(dh < 4, "the hue stays: it turned " + dh.toFixed(1) + "°")
                }
                // Dark starts from today's capsule: a color that already read stays the same.
                if (dark && ratio(row.color, Tokens.body(true)) >= 3.2) {
                    compare(String(shown), row.color, "in dark, the usual color")
                }
            }
            capsule.colorChoice = "#f2f2f4"
            capsule.themeChoice = "light"
            compare(String(capsule.styleAccent), "#3d3a4f", "White on light becomes graphite")
        }

        // A converted style draws in whole pixels at any scale (Small, Medium,
        // Large and the gallery's), without being scaled up as a finished image.
        function test_wholeMeasurements_data() {
            return Styles.styles.map(s => ({ tag: s.id, id: s.id }))
        }

        function test_wholeMeasurements(row) {
            capsule.styleId = row.id
            capsule.state = 2
            const item = capsule.styleItem
            // Every style draws at its own size: without designWidth and
            // designHeight, the only way to have a size would be scaling up
            // the finished drawing, which takes everything off the pixel grid.
            verify(item.designWidth > 0 && item.designHeight > 0, "design size declared")
            for (const u of [0.62, 0.85, 1, 1.2]) {
                capsule.unit = u
                compare(item.unit, u)
                compare(item.implicitWidth, Math.round(item.designWidth * u), "width at scale " + u)
                compare(item.implicitHeight, Math.round(item.designHeight * u), "height at scale " + u)
                compare(item.scale, 1, "no scaling up of the finished drawing")
                compare(item.parent.scale, 1, "nor the Loader")
                verify(item.y === Math.round(item.y), "on the grid: y " + item.y)
            }
            capsule.unit = Qt.binding(() => capsule.sizeScale)
            capsule.state = 0
        }

        // The Plasma animation speed (Kirigami.Units) applies to the capsule: the
        // durations in the motion table follow longDuration (200 ms at the
        // default speed; zero turns it off).
        function test_motionFollowsPlasma() {
            // The table at the Plasma speed: double with longDuration at 400 ms
            // (slow), zero with it at 0 (animations off).
            compare(Tokens.motionAt(400).fade, Tokens.motion.fade * 2, "slow Plasma")
            compare(Tokens.motionAt(400).morph, Tokens.motion.morph * 2, "slow Plasma")
            compare(Tokens.motionAt(200).rise, Tokens.motion.rise, "default speed")
            compare(Tokens.motionAt(0).pop, 0, "animation off")
            // And the style uses the current Kirigami one (read-only in QML).
            const now = Tokens.motionAt(Kirigami.Units.longDuration)
            for (const key in Tokens.motion) {
                compare(capsule.styleItem.motion[key], now[key], key)
            }
        }

        function test_stateTonesAreTheWindows() {
            // The notice on light is the shape amber (Tokens.notice): the window's
            // is a text tone, and on a large shape it turned bronze.
            const expected = { 3: Brand.info, 4: Brand.success, 5: Brand.danger, 6: Brand.info,
                               7: Brand.accent, 8: Tokens.notice }
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                for (const state in expected) {
                    capsule.state = Number(state)
                    compare(capsule.tone, Qt.color(expected[state](dark)), "state " + state)
                    verify(ratio(capsule.tone, Tokens.body(dark)) >= 3, "state " + state + " reads over the body")
                }
            }
            compare(Tokens.notice(true), Brand.warning(true), "in dark, the window amber")
            capsule.state = 0
        }

        function test_signReadsOverTheTone() {
            // The check mark, the ! and the i painted on a badge in the state
            // color: the ink that Tokens.onTone picks reads at 4.5:1 over every
            // tone, in both themes (on light, white does not read over the
            // notice amber).
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                for (const state of [3, 4, 5, 6, 7, 8]) {
                    capsule.state = state
                    const sign = Tokens.onTone(dark, capsule.tone)
                    verify(ratio(sign, capsule.tone) >= 4.5,
                           (dark ? "dark" : "light") + ", state " + state + ": " + ratio(sign, capsule.tone).toFixed(2) + ":1")
                }
            }
            capsule.state = 0
        }

        function test_doneDoesNotShareTheRecordingColor() {
            // Done is the window's turquoise. On a capsule of the same color
            // family (the Neon cyan, the palette's Turquoise), done and
            // recording would have the same color, and out of the corner of the
            // eye only the icon would tell them apart: so done goes to its
            // sibling green.
            // The OKLCH hue in degrees (rgbToOklch returns radians).
            const hue = c => Tokens.rgbToOklch(Tokens.toRgb(c))[2] * 180 / Math.PI
            const distance = (a, b) => {
                const d = Math.abs(hue(a) - hue(b)) % 360
                return Math.min(d, 360 - d)
            }
            const cases = [{ style: "neon", color: "" }, { style: "classic", color: "#1fd1c1" }]
            for (const dark of [true, false]) {
                capsule.themeChoice = dark ? "dark" : "light"
                for (const c of cases) {
                    capsule.styleId = c.style
                    capsule.colorChoice = c.color
                    capsule.state = 2
                    // Copy: a color read in JS is a reference to the property,
                    // read again after the state change.
                    const recording = capsule.tone.toString()
                    capsule.state = 4
                    verify(distance(capsule.tone, recording) >= 30,
                           c.style + " " + c.color + ": done at " + distance(capsule.tone, recording).toFixed(0) + "° from recording")
                    verify(ratio(capsule.tone, Tokens.body(dark)) >= 3, c.style + ": done reads over the body")
                }
                // Whatever is not confused keeps the window's turquoise.
                capsule.styleId = "classic"
                capsule.colorChoice = ""
                compare(capsule.tone, Qt.color(Brand.success(dark)), "Classic")
            }
            capsule.state = 0
        }

        function test_windowGrowsWithSize() {
            let previous = 0
            for (const size of ["small", "medium", "large"]) {
                capsule.sizeId = size
                verify(capsule.canvasWidth > previous, size)
                previous = capsule.canvasWidth
                compare(capsule.edgeInset, Math.round(Styles.canvas.pad * Styles.sizeScale(size)))
            }
            capsule.sizeId = "gigantic"
            compare(capsule.sizeScale, 1.0, "unknown size becomes medium")
        }

        function test_pausedDoesNotAnimate() {
            capsule.state = 2
            capsule.live = false
            verify(!capsule.styleItem.animating)
            capsule.live = true
            verify(capsule.styleItem.animating)
            capsule.state = 0
            verify(!capsule.styleItem.animating, "hidden neither")
        }
    }
}
