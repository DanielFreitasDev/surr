import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Choice card (the transcription service): icon in a square with the
 * option's gradient, name and a sentence. The chosen one gets an accent
 * border, a tinted background and the "checked" badge; the others rise a
 * little on hover. Radio button semantics for the screen reader.
 */
T.AbstractButton {
    id: control

    property string description
    property string iconName
    property var hue: Brand.hue(0)
    property bool selected: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    hoverEnabled: true
    padding: Kirigami.Units.gridUnit * 0.8
    implicitWidth: Kirigami.Units.gridUnit * 9
    implicitHeight: implicitContentHeight + topPadding + bottomPadding

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            Rectangle {
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.1)
                implicitHeight: implicitWidth
                radius: Brand.radiusControl
                gradient: Gradient {
                    GradientStop { position: 0; color: control.hue[0] }
                    GradientStop { position: 1; color: control.hue[1] }
                }
                Kirigami.Icon {
                    anchors.centerIn: parent
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    source: control.iconName
                    color: Brand.onAccent
                    isMask: true
                }
            }
            Item { Layout.fillWidth: true }
            // Badge: empty ring or filled dot with the check mark.
            Rectangle {
                Layout.alignment: Qt.AlignTop
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.05)
                implicitHeight: implicitWidth
                radius: width / 2
                color: control.selected ? Brand.accentFill(control.dark) : "transparent"
                border.width: control.selected ? 0 : 1.5
                // Component outline at 3:1 (WCAG 1.4.11), one step up
                // under the mouse, like the fields.
                border.color: control.hovered ? Brand.fieldBorderHover(control.dark) : Brand.fieldBorder(control.dark)
                Kirigami.Icon {
                    anchors.centerIn: parent
                    visible: control.selected
                    implicitWidth: Math.round(parent.width * 0.7)
                    implicitHeight: implicitWidth
                    source: "object-select-symbolic"
                    color: Brand.onAccent
                    isMask: true
                }
                scale: control.selected ? 1 : 0.9
                Behavior on scale {
                    NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
                }
            }
        }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: control.text
            color: Brand.text(control.dark)
            font.bold: true
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: Brand.typeset(control.description)
            color: Brand.text2(control.dark)
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        // Cards in the same row have the same height: the text stays on top.
        Item { Layout.fillHeight: true }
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
            // "card" step of the scale; under the mouse, the ambient layer
            // rises to "floating" (the card lifts). Selected, the ambient
            // becomes the accent glow: light emitted all around, almost no offset.
            // (The style thumbnail on the Capsule page does the same.)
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
        // Light that follows the mouse, with the card's shape: it reaches the
        // border and lights it up near the pointer, with no straight clipping (see Spotlight).
        Spotlight {
            anchors.fill: parent
            radius: Brand.radiusCard
            edge: control.selected ? 2 : 1.5
            tint: control.hue[0]
            strength: control.dark ? 0.26 : 0.18
            edgeStrength: control.dark ? 0.75 : 0.6
            pointX: spotlight.point.position.x
            pointY: spotlight.point.position.y
            active: spotlight.hovered
        }
        FocusRing {
            visible: control.visualFocus
            baseRadius: Brand.radiusCard
            dark: control.dark
        }
    }
    HoverHandler {
        id: spotlight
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
