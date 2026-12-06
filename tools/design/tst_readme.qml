/*
 * The README images that show the capsule, drawn by the capsule's own QML
 * (src/qml/capsules): the Classic's states (capsule-states) and the gallery of
 * the ten styles (capsules), each capsule in the dark and the light theme,
 * over the capsule lab's stage (tools/capsules/tst_lab.qml).
 *
 * It runs inside the nested KWin, at scale 2, through tools/design/readme.sh:
 * there the text comes out in shades of gray (the virtual output reports no
 * subpixel, and the README is seen on any screen: A06 of the PLAN) and the GPU
 * effects show up.
 *
 * Each composition is photographed twice, over black and over white:
 * readme.py extracts the exact transparent background from the two (the
 * cards' smoothed edge included), and the image sits on both the light and the
 * dark GitHub theme. That is why the capsules stay still (`live: false`, the
 * Settings gallery's frame): the two photos must be equal apart from the
 * background.
 *
 * Saves <composition>-on-<black|white>.png in the current folder.
 */
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import QtTest
import "../../src/qml/capsules"
import "../../src/qml/capsules/Styles.js" as Styles

Rectangle {
    id: root

    /// The composition on show; the others stay hidden (the window has the
    /// size of the largest and does not change: resizing on Wayland waits for
    /// the compositor).
    property string show: "states"

    readonly property int gap: 12
    /// Margin around: the card's smoothed edge does not touch the cut.
    readonly property int margin: 8

    color: "#000000"
    width: Math.max(states.width, gallery.width)
    height: Math.max(states.height, gallery.height)

    // The lab's stage (gradient and two color blobs, like a wallpaper), on a
    // card with rounded corners. Each blob is filled in the same rounded
    // rectangle: the card comes out already cropped, without a mask.
    component Stage: Shape {
        id: stage

        property bool light: false
        readonly property real radius: 14

        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: 0
                y1: 0
                x2: stage.width
                y2: 0
                GradientStop { position: 0; color: stage.light ? "#dfe6f3" : "#241b3a" }
                GradientStop { position: 1; color: stage.light ? "#f6efe7" : "#0f1d33" }
            }
            PathRectangle { width: stage.width; height: stage.height; radius: stage.radius }
        }
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: stage.width * 0.22
                centerY: stage.height * 0.3
                centerRadius: 160
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0; color: Qt.alpha("#7c5cff", stage.light ? 0.28 : 0.35) }
                GradientStop { position: 1; color: Qt.alpha("#7c5cff", 0) }
            }
            PathRectangle { width: stage.width; height: stage.height; radius: stage.radius }
        }
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: stage.width * 0.8
                centerY: stage.height * 0.75
                centerRadius: 190
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0; color: Qt.alpha("#1fd1c1", stage.light ? 0.28 : 0.35) }
                GradientStop { position: 1; color: Qt.alpha("#1fd1c1", 0) }
            }
            PathRectangle { width: stage.width; height: stage.height; radius: stage.radius }
        }
        // Outline: the light card vanishes into light GitHub's white, and the
        // dark one into dark GitHub's background, without it.
        ShapePath {
            fillColor: "transparent"
            strokeWidth: 1
            strokeColor: stage.light ? Qt.rgba(0.11, 0.09, 0.19, 0.12) : Qt.rgba(1, 1, 1, 0.10)
            PathRectangle {
                x: 0.5
                y: 0.5
                width: stage.width - 1
                height: stage.height - 1
                radius: stage.radius - 0.5
            }
        }
    }

    // A card: the stage with the capsule in the middle, still.
    component Card: Item {
        id: card

        property bool light: false
        property string styleId: "classic"
        property int phase: 2
        property string label: ""

        width: 560
        height: 128
        // The styles' glow fades out within 24 px; the card has room for it,
        // and the clip only guarantees that nothing leaves it.
        clip: true

        Stage {
            anchors.fill: parent
            light: card.light
        }

        CapsuleView {
            id: capsule

            readonly property real styleHeight: capsule.styleItem ? capsule.styleItem.height : 0

            // In the daemon's window the capsule sits at the bottom (the margin on
            // the screen side); here its middle goes to the card's middle.
            x: Math.round((card.width - width) / 2)
            y: Math.round(card.height / 2 - (height - edgeInset - styleHeight / 2))
            width: canvasWidth
            height: canvasHeight
            styleId: card.styleId
            themeChoice: card.light ? "light" : "dark"
            systemDark: !card.light
            live: false
            state: card.phase
            level: 0.7
            seconds: 3.2
        }

        Text {
            visible: card.label !== ""
            text: card.label
            x: 14
            y: 9
            // In the README the gallery appears at ~0.63 of the logical size: 18 px
            // become ~11 px on screen, the size of the 0.4 gallery's label.
            font.pixelSize: 18
            font.weight: Font.DemiBold
            color: card.light ? "#1b1830" : "#ffffff"
            opacity: 0.86
        }
    }

    // The Classic's states: recording, transcribing, done; the dark theme on
    // top, the light one below.
    Column {
        id: states
        visible: root.show === "states"
        padding: root.margin
        spacing: root.gap

        Repeater {
            model: [false, true]
            delegate: Row {
                id: line
                required property bool modelData
                spacing: root.gap

                Repeater {
                    model: [2, 3, 4]
                    delegate: Card {
                        required property int modelData
                        width: 400
                        light: line.modelData
                        phase: modelData
                    }
                }
            }
        }
    }

    // Gallery: one style per row, the dark one on the left and the light one on
    // the right (the theme is the column, the style is the row). With two
    // columns of styles, each with the dark above the light, the dark and light
    // bands alternated across the whole width and a pair blended with its
    // neighbor (build-design/f6/readme/alternativas-galeria-720.png).
    Column {
        id: gallery
        visible: root.show === "gallery"
        padding: root.margin
        spacing: root.gap

        Repeater {
            model: Styles.styles
            delegate: Row {
                id: pair
                required property var modelData
                spacing: root.gap

                Card {
                    styleId: pair.modelData.id
                    label: pair.modelData.name
                }
                Card {
                    styleId: pair.modelData.id
                    light: true
                }
            }
        }
    }

    TestCase {
        name: "Readme"
        when: windowShown

        function init() {
            failOnWarning(/./)
        }

        function shoot(composition, item, name) {
            root.show = composition
            // The styles' width springs settle in under 1 s.
            wait(1200)
            for (const backdrop of ["black", "white"]) {
                root.color = backdrop === "black" ? "#000000" : "#ffffff"
                wait(200)
                grabImage(item).save(name + "-on-" + backdrop + ".png")
            }
        }

        function test_states() {
            shoot("states", states, "capsule-states")
        }

        function test_gallery() {
            shoot("gallery", gallery, "capsules")
        }
    }
}
