import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand
import "../capsules"

/*
 * One style of the gallery: the real capsule (the same CapsuleView as the
 * daemon), frozen on a recording frame over a wallpaper. With the mouse over
 * it, it comes alive with the page's simulated voice; the others stay still,
 * so ten capsules do not animate at the same time for no reason.
 *
 * The chosen one gets an accent border and the checked badge. Radio button
 * semantics for the screen reader, like the ChoiceCard.
 */
T.AbstractButton {
    id: control

    property string styleId: "classic"
    property string description
    property string colorChoice
    property string themeChoice: "auto"
    property bool systemDark: true
    property bool selected: false
    property bool lightWallpaper: false
    /// The page's simulated voice (applies with the mouse over it).
    property real level: 0.7
    property real seconds: 3.2
    /// The window is active and animating (the `ambient` of Settings.qml).
    property bool ambient: true
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property bool lively: hovered && ambient

    Layout.fillWidth: true
    hoverEnabled: true
    padding: 0
    implicitWidth: Kirigami.Units.gridUnit * 11
    implicitHeight: preview.Layout.preferredHeight + info.implicitHeight + Math.round(Kirigami.Units.gridUnit * 1.3)

    contentItem: ColumnLayout {
        spacing: 0

        // ---- Mini stage ---------------------------------------------------
        Item {
            id: preview
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(Kirigami.Units.gridUnit * 5.4)

            Shape {
                id: wall
                anchors.fill: parent
                anchors.margins: control.selected ? 2 : 1
                preferredRendererType: Shape.CurveRenderer
                readonly property real r: Brand.radiusCard - (control.selected ? 2 : 1)
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: wall.width
                        y2: wall.height
                        GradientStop { position: 0; color: Brand.wallpaper(control.lightWallpaper).from }
                        GradientStop { position: 1; color: Brand.wallpaper(control.lightWallpaper).to }
                    }
                    PathRectangle { width: wall.width; height: wall.height; topLeftRadius: wall.r; topRightRadius: wall.r }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: wall.width * 0.2
                        centerY: wall.height * 0.25
                        focalX: centerX
                        focalY: centerY
                        centerRadius: wall.height * 1.1
                        GradientStop { position: 0; color: Qt.alpha(Brand.violet, control.lightWallpaper ? 0.3 : 0.38) }
                        GradientStop { position: 1; color: Qt.alpha(Brand.violet, 0) }
                    }
                    PathRectangle { width: wall.width; height: wall.height; topLeftRadius: wall.r; topRightRadius: wall.r }
                }
            }

            CapsuleView {
                id: mini
                styleId: control.styleId
                colorChoice: control.colorChoice
                systemAccent: Kirigami.Theme.highlightColor
                themeChoice: control.themeChoice
                systemDark: control.systemDark
                state: 2
                level: control.lively ? control.level : 0.7
                seconds: control.lively ? control.seconds : 3.2
                live: control.lively

                // The size of the style at scale 1 (constant: measuring the
                // drawing already shrunk would make the computation depend on
                // itself).
                // (Do not call this "info": it is the id of the name and
                // sentence column, and the id would win over the property in
                // the name lookup.)
                readonly property CapsuleStyle drawn: styleItem as CapsuleStyle
                readonly property real designW: drawn ? drawn.designWidth : 344
                readonly property real designH: drawn ? drawn.designHeight : 60
                // The thumbnail is the capsule drawn small, in whole pixels
                // (it used to be the large one shrunk by a fractional scale:
                // bars of 3, 2, 2, 2 px and blurry text).
                unit: Math.min(0.9, (preview.width - 16) / (designW + 36), (preview.height - 10) / (designH + 28))
                // The capsule sits at the foot of its window; the center of the
                // drawing (not that of the window) goes to the center of the
                // mini stage.
                readonly property real drawnH: designH * unit
                width: canvasWidth
                height: canvasHeight
                x: Math.round(preview.width / 2 - canvasWidth / 2)
                y: Math.round(preview.height / 2 - (canvasHeight - edgeInset - drawnH / 2))
            }
        }

        // ---- Name and sentence ---------------------------------------------------
        ColumnLayout {
            id: info
            Layout.fillWidth: true
            Layout.margins: Math.round(Kirigami.Units.gridUnit * 0.65)
            spacing: Math.round(Kirigami.Units.smallSpacing / 2)

            RowLayout {
                Layout.fillWidth: true
                QQC2.Label {
                    Layout.fillWidth: true
                    text: control.text
                    color: Brand.text(control.dark)
                    font.bold: true
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                // Badge: an empty ring or a filled dot with the check mark.
                Rectangle {
                    implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.05)
                    implicitHeight: implicitWidth
                    radius: width / 2
                    color: control.selected ? Brand.accentFill(control.dark) : "transparent"
                    border.width: control.selected ? 0 : 1.5
                    border.color: Brand.borderStrong(control.dark)
                    scale: control.selected ? 1 : 0.9
                    Behavior on scale {
                        NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
                    }
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        visible: control.selected
                        implicitWidth: Math.round(parent.width * 0.7)
                        implicitHeight: implicitWidth
                        source: "object-select-symbolic"
                        color: Brand.onAccent
                        isMask: true
                    }
                }
            }
            QQC2.Label {
                Layout.fillWidth: true
                text: Brand.typeset(control.description)
                color: Brand.text2(control.dark)
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }
    }

    background: Item {
        Kirigami.ShadowedRectangle {
            id: surface
            anchors.fill: parent
            radius: Brand.radiusCard
            color: control.selected ? Qt.tint(Brand.card(control.dark), Brand.accentSoft(control.dark))
                 : control.hovered ? Brand.cardHover(control.dark) : Brand.card(control.dark)
            border.width: control.selected ? 2 : 1
            border.color: control.selected ? Brand.accent(control.dark) : Brand.border(control.dark)
            // The "card" step of the scale; under the mouse, the ambient layer
            // rises to "floating" (the card lifts). When selected, the ambient
            // layer becomes the accent glow: light emitted all around, almost
            // without offset.
            shadow.size: Brand.shadowShape("card", "contact")[1]
            shadow.yOffset: Brand.shadowShape("card", "contact")[0]
            shadow.color: Brand.shadowTint("card", "contact", control.dark)
            Behavior on color {
                ColorAnimation { duration: Kirigami.Units.longDuration }
            }

            ShadowLayer {
                level: control.hovered ? "floating" : "card"
                dark: control.dark
                surfaceRadius: surface.radius
                shadow.size: control.selected ? 22 : Math.round(shape[1])
                shadow.yOffset: control.selected && !control.hovered ? 3 : Math.round(shape[0])
                shadow.color: control.selected ? Brand.accentGlow(control.dark) : Brand.shadowTint(level, "ambient", control.dark)
                Behavior on shadow.size {
                    NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
                }
                Behavior on shadow.yOffset {
                    NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
                }
            }
            Sheen {
                dark: control.dark
                radius: surface.radius
                inset: surface.border.width
            }
        }
        Spotlight {
            anchors.fill: parent
            radius: Brand.radiusCard
            edge: control.selected ? 2 : 1.5
            tint: control.dark ? Brand.violetSoft : Brand.accentFill(false)
            strength: control.dark ? 0.16 : 0.1
            edgeStrength: control.dark ? 0.75 : 0.6
            pointX: pointer.point.position.x
            pointY: pointer.point.position.y
            active: pointer.hovered
        }
        FocusRing {
            visible: control.visualFocus
            baseRadius: Brand.radiusCard
            dark: control.dark
        }
    }
    HoverHandler {
        id: pointer
    }
    transform: Translate {
        y: control.hovered && !control.selected ? -2 : 0
        Behavior on y {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }

    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.description: description
    Accessible.checkable: true
    Accessible.checked: selected
}
