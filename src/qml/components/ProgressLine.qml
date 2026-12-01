import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Barra de progresso: o preenchido no gradiente violeta → turquesa e um
 * brilho que corre por dentro dele enquanto o trabalho anda — barra parada
 * parece travada.
 */
T.ProgressBar {
    id: control

    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    implicitWidth: Kirigami.Units.gridUnit * 10
    implicitHeight: 6

    background: Rectangle {
        radius: height / 2
        color: control.dark ? "#2e2c44" : "#e2dfee"
    }

    contentItem: Item {
        Rectangle {
            id: fill
            width: control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            clip: true
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Brand.violet }
                GradientStop { position: 1; color: Brand.teal }
            }
            Behavior on width {
                NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }

            Rectangle {
                id: shine
                width: Kirigami.Units.gridUnit * 3
                height: parent.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0) }
                    GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.5) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
                }
                XAnimator on x {
                    running: control.visible && fill.width > shine.width && Kirigami.Units.longDuration > 1
                    loops: Animation.Infinite
                    from: -shine.width
                    to: control.width
                    duration: 1600
                }
            }
        }
    }
}
