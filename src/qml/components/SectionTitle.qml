import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Group label, in caps and spaced out, above the card. Small on purpose:
 * it organizes the page without competing with its title.
 */
RowLayout {
    id: section

    property string title
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    default property alias trailing: trailingRow.data

    Layout.fillWidth: true
    Layout.topMargin: Math.round(Kirigami.Units.gridUnit * 1.4)
    Layout.bottomMargin: Kirigami.Units.smallSpacing
    Layout.leftMargin: Kirigami.Units.smallSpacing
    spacing: Kirigami.Units.smallSpacing

    QQC2.Label {
        Layout.fillWidth: true
        text: section.title.toUpperCase()
        color: Brand.text2(section.dark)
        font.pointSize: Kirigami.Theme.smallFont.pointSize
        font.bold: true
        font.letterSpacing: 1.1
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
        Accessible.name: section.title
    }
    RowLayout {
        id: trailingRow
        spacing: Kirigami.Units.smallSpacing
    }
}
