import QtQuick
import org.kde.kirigami as Kirigami

/*
 * Campo de chave: escondido por padrão, com o olho para conferir o que foi
 * colado antes de salvar.
 */
Field {
    id: control

    property bool revealed: false

    echoMode: revealed ? TextInput.Normal : TextInput.Password
    trailingSpace: eye.width
    inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText

    IconButton {
        id: eye
        anchors.right: parent.right
        anchors.rightMargin: Math.round(Kirigami.Units.smallSpacing / 2)
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.6)
        visible: control.enabled
        icon.name: control.revealed ? "view-hidden-symbolic" : "view-visible-symbolic"
        tip: control.revealed ? "Esconder a chave" : "Mostrar a chave"
        dark: control.dark
        onClicked: control.revealed = !control.revealed
    }
}
