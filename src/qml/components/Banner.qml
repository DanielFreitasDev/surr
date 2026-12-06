import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * In-page notice (a file error, KWallet unavailable): a strip tinted in the
 * tone, with an icon and text. The text states the problem; the color only helps.
 */
Rectangle {
    id: banner

    property string text
    property string tone: "accent"   // accent | success | warning | danger
    property string iconName: {
        switch (tone) {
        case "danger": return "data-error"
        case "warning": return "data-warning"
        case "success": return "emblem-ok-symbolic"
        default: return "data-information"
        }
    }
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    implicitHeight: row.implicitHeight + Kirigami.Units.largeSpacing * 2
    radius: Brand.radiusControl + 2
    color: Brand.toneSoft(tone, dark)
    border.width: 1
    border.color: Qt.alpha(Brand.tone(tone, dark), 0.30)

    RowLayout {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        Kirigami.Icon {
            Layout.alignment: Qt.AlignTop
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            source: banner.iconName
            color: Brand.tone(banner.tone, banner.dark)
            isMask: true
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: banner.text
            color: Brand.text(banner.dark)
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
    }

    Accessible.role: Accessible.AlertMessage
    Accessible.name: text
}
