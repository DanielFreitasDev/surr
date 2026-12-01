import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Botão da janela sem moldura (minimizar, maximizar, restaurar, fechar),
 * desenhado com traços: nítido em qualquer escala e sem depender do tema de
 * ícones. Fechar acende em vermelho. Fica fora do Tab, como os botões da
 * moldura do sistema; Alt+F4 e os atalhos do KWin continuam valendo.
 */
T.Button {
    id: control

    property string kind: "close"   // minimize | maximize | restore | close
    property string tip
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property bool closeKind: kind === "close"
    readonly property color glyph: closeKind && (hovered || down) ? "#ffffff"
                                 : hovered ? Brand.text(dark) : Brand.text2(dark)
    readonly property real g: Math.round(Kirigami.Units.gridUnit * 0.56)

    implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.65)
    implicitHeight: implicitWidth
    hoverEnabled: true
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: width / 2
        color: control.closeKind ? (control.down ? "#c42b3c" : "#e0455a")
                                 : (control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark))
        opacity: control.hovered || control.down ? 1 : 0
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.shortDuration }
        }
    }

    contentItem: Item {
        Rectangle {
            visible: control.kind === "minimize"
            anchors.centerIn: parent
            width: control.g
            height: 1.5
            radius: 0.75
            color: control.glyph
        }
        Rectangle {
            visible: control.kind === "maximize"
            anchors.centerIn: parent
            width: control.g
            height: control.g
            radius: 2
            color: "transparent"
            border.width: 1.5
            border.color: control.glyph
        }
        Item {
            visible: control.kind === "restore"
            anchors.centerIn: parent
            width: control.g
            height: control.g
            Rectangle {
                x: 2.5
                y: 0
                width: parent.width - 2.5
                height: parent.height - 2.5
                radius: 2
                color: "transparent"
                border.width: 1.5
                border.color: control.glyph
            }
            Rectangle {
                x: 0
                y: 2.5
                width: parent.width - 2.5
                height: parent.height - 2.5
                radius: 2
                color: "transparent"
                border.width: 1.5
                border.color: control.glyph
            }
        }
        Rectangle {
            visible: control.closeKind
            anchors.centerIn: parent
            width: control.g * 1.35
            height: 1.5
            radius: 0.75
            rotation: 45
            color: control.glyph
        }
        Rectangle {
            visible: control.closeKind
            anchors.centerIn: parent
            width: control.g * 1.35
            height: 1.5
            radius: 0.75
            rotation: -45
            color: control.glyph
        }
    }

    QQC2.ToolTip.text: tip
    QQC2.ToolTip.visible: hovered && tip !== ""
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    Accessible.name: tip
}
