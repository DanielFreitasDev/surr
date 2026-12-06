import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/// Supporting text below a field: smaller and in the secondary color.
QQC2.Label {
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    color: Brand.text2(dark)
    font.pointSize: Kirigami.Theme.smallFont.pointSize
    wrapMode: Text.Wrap
    textFormat: Text.PlainText
    lineHeight: 1.15
}
