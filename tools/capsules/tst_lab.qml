/*
 * Capsule lab: renders every style in every phase, to PNG, reading the
 * QML straight from src/qml/capsules — nothing to build beyond the runner.
 *
 *   cd <output-dir>
 *   QT_QPA_PLATFORM=offscreen "${BUILD:-build-dev}/bin/surr-qmltest" \
 *       -input <repo>/tools/capsules/tst_lab.qml [Lab::test_style:<id>]
 *
 * Without the filter, it renders every style. In software (offscreen) the GPU
 * effects disappear (MultiEffect does not draw); to see them, the same
 * command inside
 *   xvfb-run -a -s "-screen 0 1920x1200x24" env QT_QPA_PLATFORM=xcb …
 *
 * Any QML warning fails the style. The files go to the current folder:
 * <style>-<backdrop>-<n>-<phase>-theme-<theme>.png (the light and the dark
 * capsule, each over a dark and a light wallpaper), plus the still thumbnail
 * of the gallery, the Small and Large sizes (recording and in error), the
 * capsule at the top and the long error (elide), in both themes.
 */
import QtQuick
import QtQuick.Shapes
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles
import "../design/capture.js" as Capture

Item {
    id: lab
    width: 760
    height: 240

    property bool light: false

    Rectangle {
        id: stage
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: lab.light ? "#dfe6f3" : "#241b3a" }
            GradientStop { position: 1; color: lab.light ? "#f6efe7" : "#0f1d33" }
        }

        // Two color blobs, like on a wallpaper.
        Repeater {
            model: [
                { x: 0.22, y: 0.3, r: 160, c: "#7c5cff" },
                { x: 0.8, y: 0.75, r: 190, c: "#1fd1c1" }
            ]
            delegate: Shape {
                id: blob
                required property var modelData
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
        id: test
        name: "Lab"
        when: windowShown

        function init() {
            failOnWarning(/./)
            capsule.live = true
            capsule.sizeId = "medium"
            capsule.placement = "bottom"
            capsule.colorChoice = ""
            capsule.themeChoice = "dark"
            capsule.state = 0
            lab.light = false
        }

        function test_style_data() {
            return Styles.styles.map(st => ({ tag: st.id, id: st.id }))
        }

        // The whole shot, in software at scale 2 as well (tools/design/capture.js).
        function shoot(name) {
            Capture.whole(test, stage, pixelFrame, Screen.devicePixelRatio).save(name + ".png")
        }

        function enter(state, message) {
            capsule.message = message
            capsule.level = 0.7
            capsule.seconds = 3.2
            capsule.state = state
            wait(650)
        }

        function test_style(row) {
            capsule.styleId = row.id
            const phases = [
                [1, "1-preparing", ""],
                [2, "2-recording", ""],
                [3, "3-transcribing", ""],
                [4, "4-done", ""],
                [5, "5-error", "Groq rejected the API key."],
                [6, "6-loading-model", ""],
                [7, "7-refining", ""],
                [8, "8-notice", "No speech detected"]
            ]
            for (const theme of ["dark", "light"]) {
                capsule.themeChoice = theme
                const tag = "-theme-" + theme
                for (const light of [false, true]) {
                    lab.light = light
                    for (const [state, name, message] of phases) {
                        enter(state, message)
                        shoot(row.id + (light ? "-light-" : "-dark-") + name + tag)
                    }
                    capsule.state = 0
                    wait(300)
                }
            }
            lab.light = false

            // Fits the capsule window, with the margin on the screen side.
            const item = capsule.styleItem
            verify(item, "the style loaded")
            verify(item.implicitWidth > 0 && item.implicitWidth <= Styles.canvas.width - 2 * Styles.canvas.pad,
                   "width " + item.implicitWidth)
            verify(item.implicitHeight > 0 && item.implicitHeight <= Styles.canvas.height - 2 * Styles.canvas.pad,
                   "height " + item.implicitHeight)

            for (const theme of ["dark", "light"]) {
                capsule.themeChoice = theme
                lab.light = theme === "light"
                const tag = "-theme-" + theme
                enter(5, "Could not reach the server: the request timed out after 30 seconds without any response.")
                shoot(row.id + "-5b-long-error" + tag)

                capsule.live = false
                enter(2, "")
                shoot(row.id + "-gallery-still" + tag)
                capsule.live = true

                for (const size of ["small", "large"]) {
                    capsule.sizeId = size
                    enter(2, "")
                    shoot(row.id + "-size-" + size + tag)
                    enter(5, "Groq rejected the API key.")
                    shoot(row.id + "-size-" + size + "-error" + tag)
                }
                capsule.sizeId = "medium"
                capsule.placement = "top"
                enter(2, "")
                shoot(row.id + "-top" + tag)
                capsule.placement = "bottom"
                capsule.state = 0
                wait(300)
            }
            lab.light = false
        }
    }

    // The frame of the whole shot (tools/design/capture.js): empty, draws nothing.
    Item { id: pixelFrame }
}
