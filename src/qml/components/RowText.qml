import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand
import "../capsules/CapsuleTokens.js" as CapsuleTokens

/*
 * The text of a row: optional icon in a small tinted square, the title and
 * the description right below. The description is always in view: a hint
 * hidden in a tooltip vanishes precisely for whoever needs it most.
 *
 * The icon has the page's hue, with the lightness (OKLCH) moved only as much
 * as needed to read on the little square: 3:1 in light (the component
 * minimum) and 4.5:1 in dark. Before, it was the dark end of the page's pair
 * in both themes, and in dark the violet of Transcription and App sat at
 * 2.46:1, vanishing (build-design/f5/icone-linha/). The floor is higher in
 * dark because WCAG 2's ratio overstates the contrast of dark color on a dark
 * background: the same 3:1 looks weaker there. In light, only the Capsule's
 * amber (2.45:1) changes.
 */
RowLayout {
    id: rowText

    property string title
    property string description
    property string iconName
    property color tint: Brand.accent(dark)
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    /// The little square, already composited over the card.
    readonly property color tile: Qt.tint(Brand.card(dark), Qt.alpha(tint, dark ? 0.16 : 0.11))
    /// The icon: the tint's hue, legible over the little square.
    readonly property color glyph: CapsuleTokens.legibleOn(tint, tile, dark ? Brand.rowIconContrast.dark
                                                                         : Brand.rowIconContrast.light, dark)

    spacing: Kirigami.Units.largeSpacing

    Rectangle {
        visible: rowText.iconName !== ""
        Layout.alignment: Qt.AlignTop
        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.9)
        implicitHeight: implicitWidth
        radius: Brand.radiusSmall + 2
        color: rowText.tile

        Kirigami.Icon {
            anchors.centerIn: parent
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            source: rowText.iconName
            color: rowText.glyph
            isMask: true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: Math.round(Kirigami.Units.smallSpacing / 2)

        QQC2.Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: rowText.title
            color: Brand.text(rowText.dark)
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        QQC2.Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: Brand.typeset(rowText.description)
            color: Brand.text2(rowText.dark)
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            lineHeight: 1.15
        }
    }
}
