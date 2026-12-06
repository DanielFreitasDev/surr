import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "../components/Brand.js" as Brand
import "../capsules"
import "../capsules/Styles.js" as Styles

/*
 * A piece of fake desktop with the real capsule on top: the same CapsuleView
 * as the daemon window, with the page draft. What you see here is what
 * appears on screen.
 *
 * The wallpaper is drawn with the shape of the stage (a rounded rectangle):
 * the color blobs are radial gradients on that same path, without clipping,
 * so nothing leaks past the corners, and it works the same in the software
 * renderer, where a mask (MultiEffect) would erase the whole stage.
 */
Item {
    id: stage

    property string styleId: "classic"
    property string colorChoice: ""
    property string sizeId: "medium"
    property string placement: "bottom"
    /// The capsule theme (Capsule/theme) and the window one, which is the system's.
    property string themeChoice: "auto"
    property bool systemDark: true
    property bool lightWallpaper: false
    /// The capsule state (the same integer that C++ sends).
    property int capsuleState: 0
    property real level: 0
    property real seconds: 0
    property string message: ""
    property bool live: true
    readonly property real radius: Brand.radiusCard
    readonly property real panelHeight: Math.round(Kirigami.Units.gridUnit * 1.5)

    Layout.fillWidth: true
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 12.5)

    // ---- Wallpaper (dark and light, with a smooth switch) -------------------
    component Wallpaper: Shape {
        id: wall
        property color from
        property color to
        property color blobA
        property color blobB
        property real strength: 0.4
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: 0
                y1: 0
                x2: wall.width
                y2: wall.height
                GradientStop { position: 0; color: wall.from }
                GradientStop { position: 1; color: wall.to }
            }
            PathRectangle { width: wall.width; height: wall.height; radius: stage.radius }
        }
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: wall.width * 0.22
                centerY: wall.height * 0.3
                focalX: centerX
                focalY: centerY
                centerRadius: wall.height * 0.9
                GradientStop { position: 0; color: Qt.alpha(wall.blobA, wall.strength) }
                GradientStop { position: 1; color: Qt.alpha(wall.blobA, 0) }
            }
            PathRectangle { width: wall.width; height: wall.height; radius: stage.radius }
        }
        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: wall.width * 0.82
                centerY: wall.height * 0.78
                focalX: centerX
                focalY: centerY
                centerRadius: wall.height * 0.95
                GradientStop { position: 0; color: Qt.alpha(wall.blobB, wall.strength * 0.9) }
                GradientStop { position: 1; color: Qt.alpha(wall.blobB, 0) }
            }
            PathRectangle { width: wall.width; height: wall.height; radius: stage.radius }
        }
    }

    Wallpaper {
        from: Brand.wallpaper(false).from
        to: Brand.wallpaper(false).to
        blobA: Brand.wallpaper(false).blobA
        blobB: Brand.wallpaper(false).blobB
        strength: Brand.wallpaper(false).strength
    }
    Wallpaper {
        from: Brand.wallpaper(true).from
        to: Brand.wallpaper(true).to
        blobA: Brand.wallpaper(true).blobA
        blobB: Brand.wallpaper(true).blobB
        strength: Brand.wallpaper(true).strength
        opacity: stage.lightWallpaper ? 1 : 0
        visible: opacity > 0
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.longDuration * 2; easing.type: Easing.InOutQuad }
        }
    }

    // ---- A fake panel, so the capsule has something to rest on ---------------
    Shape {
        id: panel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: stage.panelHeight
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: "transparent"
            fillColor: Brand.stagePanel(stage.lightWallpaper)
            PathRectangle {
                width: panel.width
                height: panel.height
                bottomLeftRadius: stage.radius
                bottomRightRadius: stage.radius
            }
        }
        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: Kirigami.Units.largeSpacing
            spacing: Math.round(Kirigami.Units.smallSpacing * 1.5)
            Repeater {
                model: Brand.stageApps
                delegate: Rectangle {
                    required property string modelData
                    width: Math.round(stage.panelHeight * 0.55)
                    height: width
                    radius: Math.round(width * 0.28)
                    color: Qt.alpha(modelData, stage.lightWallpaper ? 0.55 : 0.7)
                }
            }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: Kirigami.Units.largeSpacing
            text: "16:59"
            color: Brand.stageInk(stage.lightWallpaper)
            font.pixelSize: Math.round(stage.panelHeight * 0.42)
            font.features: Brand.tabular
        }
    }

    // ---- The capsule --------------------------------------------------------
    CapsuleView {
        id: capsule
        styleId: stage.styleId
        colorChoice: stage.colorChoice
        systemAccent: Kirigami.Theme.highlightColor
        sizeId: stage.sizeId
        placement: stage.placement
        themeChoice: stage.themeChoice
        systemDark: stage.systemDark
        state: stage.capsuleState
        level: stage.level
        seconds: stage.seconds
        message: stage.message
        live: stage.live

        // At the real size, unless the stage is narrower than the capsule
        // window: then it is drawn smaller (in whole pixels), never scaled up
        // or down after it is drawn.
        unit: sizeScale * Math.min(1, (stage.width - Kirigami.Units.largeSpacing) / Math.ceil(Styles.canvas.width * sizeScale))
        width: canvasWidth
        height: canvasHeight
        anchors.horizontalCenter: parent.horizontalCenter
        y: atTop ? Kirigami.Units.smallSpacing : stage.height - stage.panelHeight - Kirigami.Units.smallSpacing - height
        Behavior on y {
            NumberAnimation { duration: Kirigami.Units.longDuration * 2; easing.type: Easing.OutCubic }
        }
    }
}
