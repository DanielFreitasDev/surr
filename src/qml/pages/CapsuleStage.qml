import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "../components/Brand.js" as Brand
import "../capsules"
import "../capsules/Styles.js" as Styles

/*
 * Um pedaço de área de trabalho de mentira, com a cápsula de verdade em cima:
 * o mesmo CapsuleView da janela do daemon, com o rascunho da página. O que se
 * vê aqui é o que aparece na tela.
 *
 * O papel de parede é desenhado com a forma do palco (retângulo arredondado):
 * as manchas de cor são gradientes radiais nesse mesmo caminho, sem recorte,
 * então nada vaza pelos cantos — e funciona igual no renderizador por
 * software, onde uma máscara (MultiEffect) apagaria o palco inteiro.
 */
Item {
    id: stage

    property string styleId: "classica"
    property string colorChoice: ""
    property string sizeId: "medium"
    property string placement: "bottom"
    /// O tema da cápsula (Capsule/theme) e o da janela, que é o do sistema.
    property string themeChoice: "auto"
    property bool systemDark: true
    property bool lightWallpaper: false
    /// O estado da cápsula (o mesmo inteiro que o C++ manda).
    property int capsuleState: 0
    property real level: 0
    property real seconds: 0
    property string message: ""
    property bool live: true
    readonly property real radius: Brand.radiusCard
    readonly property real panelHeight: Math.round(Kirigami.Units.gridUnit * 1.5)

    Layout.fillWidth: true
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 12.5)

    // ---- Papel de parede (escuro e claro, com troca suave) -------------------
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

    // ---- Um painel de mentira, para a cápsula ter onde se apoiar -------------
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
            font.features: { "tnum": 1 }
        }
    }

    // ---- A cápsula ----------------------------------------------------------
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

        // Do tamanho de verdade, a não ser que o palco seja mais estreito
        // que a janela da cápsula: aí ela é desenhada menor (em pixels
        // inteiros), nunca ampliada ou reduzida depois de pronta.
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
