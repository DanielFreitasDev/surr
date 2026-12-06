/*
 * Measured contrast of every capsule style: style × theme × wallpaper
 * × phase. Reads the QML straight from src/qml/capsules, nothing to build
 * beyond the runner.
 *
 *   QT_QPA_PLATFORM=offscreen "${BUILD:-build-dev}/bin/surr-qmltest" \
 *       -input <repo>/tools/capsules/tst_contrast.qml [Contrast::test_style:<id>]
 *
 * (with a GPU: the same inside xvfb-run … QT_QPA_PLATFORM=xcb, like the
 * lab). Each "CONTRAST" line of the output is a measurement:
 * style, theme, backdrop, phase, the text (only its size, never its content),
 * the text color, the color of the body behind it and the WCAG ratio.
 *
 * How it measures: the text color is the declared one (with its opacity and
 * its parents'); the background is what is really drawn in the text's box, in
 * the scene image (glass over the wallpaper included). In each row of
 * pixels of the box, each pixel is a candidate for background: those within
 * 5 % of the row's highest ink × pixel ratio are the body between the
 * letters, and the row's background is their median, regardless of how much
 * stroke the row has (the worst of the group would be the weakest smoothed
 * edge of the letter, or a subpixel fringe). A row with fewer than 3 pixels of
 * body (the top stroke of the "T" and the serifs of the bold monospace
 * "INIT") is left out: there the group would be almost all fringe. Only
 * rows with a letter stroke count (some pixel under 1.6:1 from the ink):
 * the text box is taller than the letters and, in a compact pill (Minimal),
 * the first and last row fall on the edge, where there is no letter at all.
 * The worst row counts: a striped background (the Terminal's scan lines)
 * enters the calculation. Each failure saves the scene as a PNG in the
 * current folder, to be looked at. Text of 3 characters or more needs 4.5:1; a
 * sign of 1 or 2 (✓, i), 3:1 (state shape), measured in the box widened
 * 6 px on each side, because its own is almost only the stroke.
 *
 * Glow and text halo (Neon, Terminal) are copies of the same text, with a low
 * alpha, in the same place or 1–2 px away: of each group of equal, adjacent
 * texts only the most opaque is measured, because it is the one that is read;
 * the copies are decoration behind it.
 *
 * It measures the still scene (live = false, like the gallery thumbnail): in
 * the middle of a blink (the Terminal's REC dot) the measurement would catch
 * the dark half of the cycle.
 *
 * The backdrops are the lab's (dark and light, with color blobs) and the
 * extremes, pure black and white: that is where a translucent body loses most.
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

    /// "dark" | "light" | "black" | "white"
    property string backdrop: "dark"
    readonly property bool light: backdrop === "light" || backdrop === "white"
    readonly property bool plain: backdrop === "black" || backdrop === "white"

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

        // The lab's blobs (only on the colored backdrops).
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
        name: "Contrast"
        when: windowShown

        function init() {
            failOnWarning(/./)
            capsule.live = true
            capsule.sizeId = "medium"
            capsule.placement = "bottom"
            capsule.colorChoice = ""
            capsule.themeChoice = "dark"
            capsule.state = 0
            lab.backdrop = "dark"
        }

        function test_style_data() {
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

        /// Every visible Text of the style, with its effective opacity.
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

        /// The ratio of the text over the background of one row of the image: of
        /// the pixels within 5 % of the highest ink × pixel ratio (the body), the
        /// median, with the ink composited over the pixel itself (translucent
        /// text). Returns [ratio, background, has stroke].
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

        /// The text that is read: of each group of copies (same text, within
        /// 3 px), the most opaque.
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

        /// Measures every readable text in the scene; returns the failures.
        function measure(styleId, theme, phaseName) {
            const failures = []
            const image = grabImage(stage)
            const found = readable(texts(capsule.styleItem, []))
            verify(found.length > 0, styleId + " " + phaseName + ": no visible text")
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
                console.log(["CONTRAST", styleId, theme, lab.backdrop, phaseName,
                             sign ? "sign" : "text(" + t.item.text.length + ")",
                             hex(ink[0], ink[1], ink[2]) + (a < 0.99 ? "@" + a.toFixed(2) : ""),
                             hex(worstBg[0], worstBg[1], worstBg[2]),
                             worst.toFixed(2)].join("\t"))
                if (worst < need) {
                    image.save(["failed", styleId, theme, lab.backdrop, phaseName].join("-") + ".png")
                    failures.push(theme + " over " + lab.backdrop + ", " + phaseName + ": "
                                  + worst.toFixed(2) + ":1 (minimum " + need + ")")
                }
            }
            return failures
        }

        function test_style(row) {
            capsule.styleId = row.id
            capsule.live = false
            capsule.level = 0.7
            capsule.seconds = 3.2
            const phases = [
                [1, "preparing", ""],
                [2, "recording", ""],
                [3, "transcribing", ""],
                [4, "done", ""],
                [5, "error", "Groq rejected the API key."],
                [6, "loading", ""],
                [7, "refining", ""],
                [8, "notice", "No speech detected"]
            ]
            let failures = []
            for (const [state, name, message] of phases) {
                capsule.message = message
                capsule.state = state
                wait(650)
                for (const theme of ["dark", "light"]) {
                    capsule.themeChoice = theme
                    wait(450)
                    for (const backdrop of ["dark", "light", "black", "white"]) {
                        lab.backdrop = backdrop
                        wait(60)
                        failures = failures.concat(measure(row.id, theme, name))
                    }
                }
                capsule.themeChoice = "dark"
                lab.backdrop = "dark"
            }
            capsule.state = 0
            wait(300)
            // All measurements come out before the verdict: one failure does not
            // hide the others.
            verify(failures.length === 0, failures.join("; "))
        }
    }
}
