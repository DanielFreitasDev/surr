import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Linha com interruptor. A linha inteira é o interruptor (T.Switch): clicar
 * em qualquer ponto dela, ou Espaço com o foco nela, liga e desliga. Alvo
 * grande, e o leitor de tela anuncia título, descrição e estado juntos.
 */
T.Switch {
    id: control

    property string description
    property string iconName
    property color tint: Brand.accent(dark)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property real edge: Kirigami.Units.gridUnit

    Layout.fillWidth: true
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5

    leftPadding: edge
    rightPadding: edge + (indicator ? indicator.width : 0) + spacing
    topPadding: Math.round(Kirigami.Units.gridUnit * 0.75)
    bottomPadding: topPadding
    spacing: Kirigami.Units.largeSpacing

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Math.max(implicitContentHeight, implicitIndicatorHeight) + topPadding + bottomPadding

    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    indicator: ToggleTrack {
        x: control.width - width - control.edge
        y: Math.round((control.height - height) / 2)
        checked: control.checked
        down: control.down
        dark: control.dark
    }

    contentItem: RowText {
        title: control.text
        description: control.description
        iconName: control.iconName
        tint: control.tint
        dark: control.dark
    }

    background: Item {
        RowDivider { row: control }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            radius: Brand.radiusControl
            color: control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark)
            opacity: control.hovered || control.down ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        FocusRing {
            visible: control.visualFocus
            inset: 3
            dark: control.dark
        }
    }

    Accessible.name: text
    Accessible.description: description
}
