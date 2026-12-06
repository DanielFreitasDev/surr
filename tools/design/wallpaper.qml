/*
 * Wallpaper for the nested KWin (tools/design/nested-kwin.sh): a fullscreen
 * window, light or dark, with two color blobs like a wallpaper's, so the
 * capsule and the window are seen over something. It stays up for the length
 * of the test case (the script captures in the middle of it).
 *
 *   /usr/lib/qt6/bin/qmltestrunner -input tools/design/wallpaper.qml Wallpaper::test_dark
 *   /usr/lib/qt6/bin/qmltestrunner -input tools/design/wallpaper.qml Wallpaper::test_light
 *   (… Wallpaper::test_busy: half light, half dark, with stripes)
 *   (… Wallpaper::test_stage_light and Wallpaper::test_stage_dark: the capsule
 *    lab's stage in fullscreen, with the blobs as radial gradients, borderless;
 *    it is the background of the README images, tools/design/readme.sh)
 */
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import QtQuick.Window
import QtTest

Item {
    id: root
    width: 64
    height: 64

    property string kind: "dark"
    readonly property bool light: kind === "light" || kind === "stage-light"
    readonly property bool stage: kind === "stage-light" || kind === "stage-dark"

    Window {
        id: wall
        visible: true
        visibility: Window.FullScreen
        color: root.light ? "#dfe6f3" : "#1b1f2e"
        flags: Qt.FramelessWindowHint

        Rectangle {
            anchors.fill: parent
            visible: root.kind === "light" || root.kind === "dark"
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: root.light ? "#dfe6f3" : "#241b3a" }
                GradientStop { position: 1; color: root.light ? "#f6efe7" : "#0f1d33" }
            }
            Repeater {
                model: [{ x: 0.22, y: 0.35, r: 520, c: "#7c5cff" }, { x: 0.78, y: 0.8, r: 620, c: "#1fd1c1" }]
                delegate: Rectangle {
                    id: spot
                    required property var modelData
                    x: wall.width * modelData.x - modelData.r
                    y: wall.height * modelData.y - modelData.r
                    width: modelData.r * 2
                    height: width
                    radius: width / 2
                    gradient: Gradient {
                        orientation: Gradient.Vertical
                        GradientStop { position: 0; color: Qt.alpha(spot.modelData.c, 0) }
                        GradientStop { position: 0.5; color: Qt.alpha(spot.modelData.c, root.light ? 0.22 : 0.30) }
                        GradientStop { position: 1; color: Qt.alpha(spot.modelData.c, 0) }
                    }
                }
            }
        }
        // Stage: the colors and blobs of the capsule lab
        // (tools/capsules/tst_lab.qml) and of the README cards, with the
        // radius proportional to the screen height. The radial gradient fades
        // the blob out to the edge, without the circle outline of the modes
        // above.
        Shape {
            anchors.fill: parent
            visible: root.stage
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: 0
                    y1: 0
                    x2: wall.width
                    y2: 0
                    GradientStop { position: 0; color: root.light ? "#dfe6f3" : "#241b3a" }
                    GradientStop { position: 1; color: root.light ? "#f6efe7" : "#0f1d33" }
                }
                PathRectangle { width: wall.width; height: wall.height }
            }
            // A ShapePath is not an item: a Repeater does not create it, so
            // the two blobs are written out.
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: wall.width * 0.22
                    centerY: wall.height * 0.3
                    centerRadius: wall.height * 0.67
                    focalX: centerX
                    focalY: centerY
                    GradientStop { position: 0; color: Qt.alpha("#7c5cff", root.light ? 0.28 : 0.35) }
                    GradientStop { position: 1; color: Qt.alpha("#7c5cff", 0) }
                }
                PathRectangle { width: wall.width; height: wall.height }
            }
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: wall.width * 0.8
                    centerY: wall.height * 0.75
                    centerRadius: wall.height * 0.79
                    focalX: centerX
                    focalY: centerY
                    GradientStop { position: 0; color: Qt.alpha("#1fd1c1", root.light ? 0.28 : 0.35) }
                    GradientStop { position: 1; color: Qt.alpha("#1fd1c1", 0) }
                }
                PathRectangle { width: wall.width; height: wall.height }
            }
        }
        // Busy: light and dark stripes under where the capsule appears, the
        // worst case for legibility.
        Row {
            anchors.fill: parent
            visible: root.kind === "busy"
            Repeater {
                model: 24
                delegate: Rectangle {
                    required property int index
                    width: wall.width / 24
                    height: wall.height
                    color: ["#f4f4f4", "#20242c", "#ffcf6b", "#3fb6ff", "#9bd18b", "#7c5cff"][index % 6]
                }
            }
        }
    }

    TestCase {
        name: "Wallpaper"
        when: windowShown
        function test_dark() { root.kind = "dark"; wait(45000) }
        function test_light() { root.kind = "light"; wait(45000) }
        function test_busy() { root.kind = "busy"; wait(45000) }
        function test_stage_light() { root.kind = "stage-light"; wait(45000) }
        function test_stage_dark() { root.kind = "stage-dark"; wait(45000) }
    }
}
