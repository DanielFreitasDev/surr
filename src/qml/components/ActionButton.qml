import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Button. Tones:
 *   primary    brand gradient with a glow; one main action per area
 *   secondary  surface with a border (the default)
 *   ghost      text only, background shows on hover
 *   danger     red text, tinted background on hover (delete)
 *   dangerQuiet the delete that repeats on every item of a list: text
 *               with the weight of its neighbors and only the trash can red;
 *               on hover, press and focus, all red, like danger. A red
 *               "Delete" on every History card competed with the dictated
 *               text (build-design/f5/apagar/alternativas.png); what protects
 *               is the confirmation dialog, which stays red.
 *   dangerFill solid red, for confirming something irreversible
 * Sinks slightly when pressed. Disabled: the solid tones become a lowered
 * surface with muted text, with no accent or glow (half opacity weighed
 * differently in each theme: lavender that vanished in light, violet that
 * looked almost active in dark; build-design/f5/botao/alternativas.png); the
 * others go to half opacity. The text stays bold: enabling it does not change
 * the width.
 */
T.Button {
    id: control

    property string tone: "secondary"
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property bool filled: tone === "primary" || tone === "dangerFill"
    /// Solid and disabled: lowered surface, no accent.
    readonly property bool inert: filled && !enabled
    /// dangerQuiet lights up (all red) when the action is about to happen.
    readonly property bool armed: tone === "dangerQuiet" && (hovered || down || visualFocus)
    readonly property color foreground: {
        if (inert) return Brand.text3(dark)
        if (filled) return Brand.onAccent
        if (tone === "danger" || armed) return Brand.danger(dark)
        return Brand.text(dark)
    }
    readonly property color iconColor: tone === "dangerQuiet" ? Brand.danger(dark) : foreground

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    hoverEnabled: true
    padding: Math.round(Kirigami.Units.gridUnit * 0.45)
    leftPadding: Math.round(Kirigami.Units.gridUnit * (text === "" ? 0.5 : 0.85))
    rightPadding: leftPadding
    spacing: Math.round(Kirigami.Units.smallSpacing * 1.5)
    font.bold: control.filled
    icon.width: Kirigami.Units.iconSizes.small
    icon.height: Kirigami.Units.iconSizes.small
    opacity: enabled || filled ? 1 : 0.45
    scale: down ? 0.97 : 1

    Behavior on scale {
        NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
    }
    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    contentItem: RowLayout {
        spacing: control.spacing
        Item { Layout.fillWidth: true }
        Kirigami.Icon {
            visible: control.icon.name !== ""
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: control.icon.width
            implicitHeight: control.icon.height
            source: control.icon.name
            color: control.iconColor
            isMask: true
        }
        QQC2.Label {
            visible: control.text !== ""
            Layout.alignment: Qt.AlignVCenter
            text: control.text
            font: control.font
            color: control.foreground
            elide: Text.ElideRight
            textFormat: Text.PlainText
            // Follows the state layer, which comes in at shortDuration.
            Behavior on color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        Item { Layout.fillWidth: true }
    }

    background: Item {
        implicitWidth: Kirigami.Units.gridUnit * 2
        implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.95)

        // Colored glow under the main button, stronger on hover.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            visible: control.filled && !control.inert
            radius: Brand.radiusControl
            color: control.tone === "primary" ? Brand.accentFill(control.dark) : Brand.dangerFill(control.dark)
            shadow.size: control.hovered && control.enabled ? 18 : 10
            shadow.yOffset: 3
            shadow.color: control.tone === "primary" ? Brand.accentGlow(control.dark)
                                                     : Qt.alpha(Brand.dangerFill(control.dark), 0.35)
            Behavior on shadow.size {
                NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            visible: control.tone === "primary" && !control.inert
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Brand.accentFill(control.dark) }
                GradientStop { position: 1; color: control.dark ? Brand.orchid : Brand.violet }
            }
        }
        // Surface of the tones without fill, and that of the disabled solid
        // one (a step below the card, like the field).
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            visible: !control.filled || control.inert
            color: control.inert ? Brand.inset(control.dark)
                 : control.tone === "secondary" ? Brand.raised(control.dark) : "transparent"
            border.width: control.tone === "secondary" ? 1 : 0
            border.color: Brand.borderStrong(control.dark)
        }
        // State layer: lightens on hover and darkens when pressed.
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            color: {
                if (control.filled) return control.down ? Brand.fillPressed : Brand.fillHover
                if (control.tone === "danger" || control.tone === "dangerQuiet") return Brand.dangerSoft(control.dark)
                return control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark)
            }
            opacity: (control.hovered || control.down) && control.enabled ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        // Thin line of light on top of the solid button: gives volume without a heavy shadow.
        Rectangle {
            visible: control.filled && !control.inert
            x: Brand.radiusControl
            width: parent.width - Brand.radiusControl * 2
            height: 1
            color: Brand.fillSheen
        }
        FocusRing {
            visible: control.visualFocus
            dark: control.dark
        }
    }

    Accessible.name: text
}
