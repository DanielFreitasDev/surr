import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Controle deslizante: trilho fino, a parte preenchida no gradiente da marca e
 * um puxador branco que cresce sob o cursor. A roda do mouse rola a página
 * (`wheelEnabled` falso, o padrão do template).
 */
T.Slider {
    id: control

    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitHandleWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitHandleHeight + topPadding + bottomPadding)
    hoverEnabled: true
    padding: 4
    opacity: enabled ? 1 : 0.5

    background: Item {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        implicitWidth: Kirigami.Units.gridUnit * 10
        implicitHeight: 6
        width: control.availableWidth
        height: implicitHeight

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: control.dark ? "#2e2c44" : "#e2dfee"
        }
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Brand.accentFill(control.dark) }
                GradientStop { position: 1; color: Brand.orchid }
            }
        }
    }

    handle: Kirigami.ShadowedRectangle {
        property real knobSize: control.pressed || control.hovered ? Math.round(Kirigami.Units.gridUnit * 1.15)
                                                                          : Math.round(Kirigami.Units.gridUnit * 1.0)
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.15)
        implicitHeight: implicitWidth
        width: knobSize
        height: knobSize
        radius: knobSize / 2
        color: "#ffffff"
        border.width: 2
        border.color: Brand.accentFill(control.dark)
        shadow.size: 8
        shadow.yOffset: 1
        shadow.color: Brand.shadow(control.dark)

        Behavior on knobSize {
            NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: parent.radius
            dark: control.dark
        }
    }
}
