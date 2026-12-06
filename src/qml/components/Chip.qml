import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Small status badge ("Downloaded", "recommended", "failed"): a pill tinted
 * in the tone, with an optional dot or icon. The text always states the
 * status — color reinforces, it is never the only cue (WCAG 1.4.1).
 */
Rectangle {
    id: chip

    property string text
    property string tone: "neutral"   // neutral | accent | success | warning | danger
    property string iconName
    property bool dot: false
    property bool pulse: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    implicitWidth: row.implicitWidth + Math.round(Kirigami.Units.gridUnit * 0.9)
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.25)
    radius: height / 2
    color: Brand.toneSoft(tone, dark)

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: Math.round(Kirigami.Units.smallSpacing * 1.2)

        Rectangle {
            visible: chip.dot
            implicitWidth: 6
            implicitHeight: 6
            radius: 3
            color: Brand.tone(chip.tone, chip.dark)
            SequentialAnimation on opacity {
                running: chip.pulse && chip.visible && Kirigami.Units.longDuration > 1
                loops: Animation.Infinite
                NumberAnimation { to: 0.3; duration: 700; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1.0; duration: 700; easing.type: Easing.InOutSine }
            }
        }
        Kirigami.Icon {
            visible: chip.iconName !== ""
            implicitWidth: Math.round(Kirigami.Units.iconSizes.small * 0.8)
            implicitHeight: implicitWidth
            source: chip.iconName
            color: Brand.tone(chip.tone, chip.dark)
            isMask: true
        }
        QQC2.Label {
            text: chip.text
            color: Brand.tone(chip.tone, chip.dark)
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            font.bold: true
            // "Downloading 42%", "60%": the number changes without the text jiggling.
            font.features: Brand.tabular
            textFormat: Text.PlainText
        }
    }

    Accessible.role: Accessible.StaticText
    Accessible.name: text
}
