import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Number with − and +, pill-shaped, and the unit beside it ("ms", "min").
 * The value can be typed. The mouse wheel does not change it (`wheelEnabled`
 * stays at the default of false): it scrolls the page.
 */
RowLayout {
    id: stepper

    property alias from: spin.from
    property alias to: spin.to
    property alias stepSize: spin.stepSize
    property alias value: spin.value
    property string unit
    property string accessibleName
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    signal valueModified()

    spacing: Kirigami.Units.smallSpacing
    opacity: enabled ? 1 : 0.5

    T.SpinBox {
        id: spin

        objectName: "spin"
        editable: true
        // The value changes on every click: digits of the same width.
        font.features: Brand.tabular
        hoverEnabled: true
        onValueModified: stepper.valueModified()

        implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                                contentItem.implicitWidth + leftPadding + rightPadding)
        implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                                 implicitContentHeight + topPadding + bottomPadding)
        leftPadding: down.indicator ? down.indicator.width : 0
        rightPadding: up.indicator ? up.indicator.width : 0

        validator: IntValidator {
            locale: spin.locale.name
            bottom: Math.min(spin.from, spin.to)
            top: Math.max(spin.from, spin.to)
        }

        contentItem: TextInput {
            text: spin.displayText
            font: spin.font
            color: Brand.text(stepper.dark)
            selectionColor: Brand.accentFill(stepper.dark)
            selectedTextColor: Brand.onAccent
            horizontalAlignment: Qt.AlignHCenter
            verticalAlignment: Qt.AlignVCenter
            readOnly: !spin.editable
            validator: spin.validator
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            selectByMouse: true
            clip: width < implicitWidth
        }

        up.indicator: StepperButton {
            x: spin.width - width
            height: spin.height
            plus: true
            pressed: spin.up.pressed
            hovered: spin.up.hovered
            enabled: spin.value < spin.to
            dark: stepper.dark
        }
        down.indicator: StepperButton {
            x: 0
            height: spin.height
            plus: false
            pressed: spin.down.pressed
            hovered: spin.down.hovered
            enabled: spin.value > spin.from
            dark: stepper.dark
        }

        background: Item {
            implicitWidth: Kirigami.Units.gridUnit * 7
            implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.05)
            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                radius: height / 2
                color: "transparent"
                border.width: 3
                border.color: Brand.accentSoft(stepper.dark)
                opacity: spin.activeFocus ? 1 : 0
            }
            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: Brand.inset(stepper.dark)
                border.width: 1
                border.color: spin.activeFocus ? Brand.accent(stepper.dark)
                            : spin.hovered ? Brand.fieldBorderHover(stepper.dark)
                            : Brand.fieldBorder(stepper.dark)
            }
        }

        Accessible.name: stepper.accessibleName
    }

    QQC2.Label {
        visible: stepper.unit !== ""
        text: stepper.unit
        color: Brand.text2(stepper.dark)
    }
}
