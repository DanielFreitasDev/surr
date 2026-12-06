import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n

/*
 * Key field: hidden by default, with the eye to check what was pasted
 * before saving.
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
        tip: control.revealed ? KI18n.i18n("Hide the key") : KI18n.i18n("Show the key")
        dark: control.dark
        onClicked: control.revealed = !control.revealed
    }
}
