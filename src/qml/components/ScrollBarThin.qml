import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Barra de rolagem fina, que só aparece enquanto se rola ou com o mouse por
 * perto, e engorda sob o cursor para ficar fácil de agarrar.
 */
T.ScrollBar {
    id: control

    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)
    padding: 3
    hoverEnabled: true
    minimumSize: orientation === Qt.Horizontal ? height / width : width / height
    visible: policy !== T.ScrollBar.AlwaysOff && size < 1.0

    contentItem: Rectangle {
        implicitWidth: control.interactive ? (control.hovered || control.pressed ? 8 : 5) : 3
        implicitHeight: implicitWidth
        radius: width / 2
        color: control.pressed ? Brand.text2(control.dark) : Brand.text3(control.dark)
        opacity: control.policy === T.ScrollBar.AlwaysOn || control.active || control.hovered ? 0.85 : 0

        Behavior on implicitWidth {
            NumberAnimation { duration: Kirigami.Units.shortDuration }
        }
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.longDuration }
        }
    }
}
