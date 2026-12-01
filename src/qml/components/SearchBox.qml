import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Busca: lupa à esquerda, limpar à direita quando há texto, e Ctrl+F leva o
 * foco para ela (como o Kirigami.SearchField que ela substitui).
 */
Field {
    id: control

    leadingSpace: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
    trailingSpace: clear.visible ? clear.width : 0
    inputMethodHints: Qt.ImhNoPredictiveText

    Kirigami.Icon {
        anchors.left: parent.left
        anchors.leftMargin: Math.round(Kirigami.Units.gridUnit * 0.7)
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: Kirigami.Units.iconSizes.small
        implicitHeight: Kirigami.Units.iconSizes.small
        source: "search-symbolic"
        color: control.activeFocus ? Brand.accent(control.dark) : Brand.text3(control.dark)
        isMask: true
    }
    IconButton {
        id: clear
        anchors.right: parent.right
        anchors.rightMargin: Math.round(Kirigami.Units.smallSpacing / 2)
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.6)
        visible: control.length > 0
        icon.name: "edit-clear-symbolic"
        tip: "Limpar a busca"
        dark: control.dark
        onClicked: {
            control.clear()
            control.forceActiveFocus()
        }
    }
    // `sequences`, não `sequence`: fora do tema do KDE (o contêiner do CI), a
    // tecla padrão "Buscar" tem mais de uma combinação, e `sequence` liga só
    // uma e avisa no log.
    Shortcut {
        sequences: [StandardKey.Find]
        onActivated: control.forceActiveFocus()
    }
}
