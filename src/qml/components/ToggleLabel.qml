import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

/*
 * The text of a pill that toggles on and off ("Favorites only", the phase
 * chips of the Capsule): bold when checked, but always with the width of the
 * bold. Without that, checking widened the pill by 3–4 px and, in a Flow,
 * pushed the neighbors: the state changed the layout, and §7 of the visual
 * system asks for states without a jump.
 *
 * The font is the theme's in points (`pointSize`), as in the whole window.
 */
Item {
    id: root

    property string text: ""
    property color color: Kirigami.Theme.textColor
    /// Checked: the text in bold (the width does not change).
    property bool strong: false
    /// The size in points; the default is the theme font's.
    property real pointSize: Kirigami.Theme.defaultFont.pointSize

    implicitWidth: Math.ceil(bold.advanceWidth)
    implicitHeight: label.implicitHeight

    TextMetrics {
        id: bold
        font.family: label.font.family
        font.pointSize: root.pointSize
        font.bold: true
        text: root.text
    }

    QQC2.Label {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.color
        font.pointSize: root.pointSize
        font.bold: root.strong
        textFormat: Text.PlainText
    }
}
