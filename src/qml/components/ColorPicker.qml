import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "Brand.js" as Brand

/*
 * Free color: the saturation and brightness square, the hue strip and the
 * hexadecimal code, as in image editors. Emits `picked(color)` on every
 * change made by the user (drag, arrows, typing); whoever uses it saves.
 *
 * Mouse and keyboard: the square and the strip take focus (Tab) and move with
 * the arrows (Shift moves more). Dragging does not let the page scroll along.
 */
Item {
    id: picker

    property color value: Brand.violet
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    signal picked(color value)

    // HSV kept separately: on a gray Qt returns hue -1, and the hue the
    // user chose must not vanish just because they took the saturation away.
    property real hue: 0.72
    property real sat: 0.65
    property real val: 0.95
    property bool internal: false

    function syncFromValue() {
        if (value.hsvHue >= 0) {
            hue = value.hsvHue
        }
        sat = value.hsvSaturation
        val = value.hsvValue
    }
    function commit() {
        internal = true
        value = Qt.hsva(hue, sat, val, 1)
        internal = false
        picked(value)
    }
    onValueChanged: {
        if (!internal) {
            syncFromValue()
        }
        if (!hex.activeFocus) {
            hex.text = value.toString()
        }
    }
    Component.onCompleted: {
        syncFromValue()
        hex.text = value.toString()
    }

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight

    component Knob: Rectangle {
        property color fill
        width: Math.round(Kirigami.Units.gridUnit * 0.95)
        height: width
        radius: width / 2
        color: fill
        border.width: 2
        border.color: Brand.handleRing
        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            radius: width / 2
            color: "transparent"
            border.width: 1
            border.color: Brand.handleRingOuter
        }
    }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: Kirigami.Units.largeSpacing

        // ---- Saturation (→) and brightness (↑) -----------------------------
        Item {
            id: pad
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(Kirigami.Units.gridUnit * 6.5)
            activeFocusOnTab: true
            Accessible.role: Accessible.Slider
            Accessible.name: KI18n.i18n("Saturation and brightness")

            Rectangle {
                anchors.fill: parent
                radius: Brand.radiusControl
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    // fixed color: the saturation plane goes from white to the pure color
                    GradientStop { position: 0; color: "#ffffff" }
                    GradientStop { position: 1; color: Qt.hsva(picker.hue, 1, 1, 1) }
                }
            }
            Rectangle {
                anchors.fill: parent
                radius: Brand.radiusControl
                border.width: 1
                border.color: Brand.border(picker.dark)
                gradient: Gradient {
                    GradientStop { position: 0; color: "transparent" }
                    // fixed color: brightness goes down to black
                    GradientStop { position: 1; color: "#000000" }
                }
            }
            Knob {
                fill: picker.value
                x: picker.sat * pad.width - width / 2
                y: (1 - picker.val) * pad.height - height / 2
            }
            FocusRing {
                visible: pad.activeFocus
                dark: picker.dark
            }
            MouseArea {
                anchors.fill: parent
                preventStealing: true
                cursorShape: Qt.CrossCursor
                function pick(mouse) {
                    picker.sat = Math.max(0, Math.min(1, mouse.x / width))
                    picker.val = Math.max(0, Math.min(1, 1 - mouse.y / height))
                    picker.commit()
                }
                onPressed: (mouse) => {
                    pad.forceActiveFocus(Qt.MouseFocusReason)
                    pick(mouse)
                }
                onPositionChanged: (mouse) => pick(mouse)
            }
            Keys.onPressed: (event) => {
                const step = event.modifiers & Qt.ShiftModifier ? 0.1 : 0.02
                if (event.key === Qt.Key_Left) picker.sat = Math.max(0, picker.sat - step)
                else if (event.key === Qt.Key_Right) picker.sat = Math.min(1, picker.sat + step)
                else if (event.key === Qt.Key_Up) picker.val = Math.min(1, picker.val + step)
                else if (event.key === Qt.Key_Down) picker.val = Math.max(0, picker.val - step)
                else return
                picker.commit()
                event.accepted = true
            }
        }

        // ---- Hue --------------------------------------------------------------
        Item {
            id: hueBar
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(Kirigami.Units.gridUnit * 0.95)
            activeFocusOnTab: true
            Accessible.role: Accessible.Slider
            Accessible.name: KI18n.i18n("Hue")

            Rectangle {
                anchors.fill: parent
                radius: height / 2
                border.width: 1
                border.color: Brand.border(picker.dark)
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Qt.hsva(0.0, 1, 1, 1) }
                    GradientStop { position: 0.167; color: Qt.hsva(0.167, 1, 1, 1) }
                    GradientStop { position: 0.333; color: Qt.hsva(0.333, 1, 1, 1) }
                    GradientStop { position: 0.5; color: Qt.hsva(0.5, 1, 1, 1) }
                    GradientStop { position: 0.667; color: Qt.hsva(0.667, 1, 1, 1) }
                    GradientStop { position: 0.833; color: Qt.hsva(0.833, 1, 1, 1) }
                    GradientStop { position: 1.0; color: Qt.hsva(1.0, 1, 1, 1) }
                }
            }
            Knob {
                fill: Qt.hsva(picker.hue, 1, 1, 1)
                anchors.verticalCenter: parent.verticalCenter
                x: picker.hue * hueBar.width - width / 2
            }
            FocusRing {
                visible: hueBar.activeFocus
                baseRadius: hueBar.height / 2
                dark: picker.dark
            }
            MouseArea {
                anchors.fill: parent
                anchors.topMargin: -4
                anchors.bottomMargin: -4
                preventStealing: true
                function pick(mouse) {
                    picker.hue = Math.max(0, Math.min(0.9999, mouse.x / width))
                    picker.commit()
                }
                onPressed: (mouse) => {
                    hueBar.forceActiveFocus(Qt.MouseFocusReason)
                    pick(mouse)
                }
                onPositionChanged: (mouse) => pick(mouse)
            }
            Keys.onPressed: (event) => {
                const step = event.modifiers & Qt.ShiftModifier ? 0.05 : 0.01
                if (event.key === Qt.Key_Left) picker.hue = Math.max(0, picker.hue - step)
                else if (event.key === Qt.Key_Right) picker.hue = Math.min(0.9999, picker.hue + step)
                else return
                picker.commit()
                event.accepted = true
            }
        }

        // ---- Code ----------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Rectangle {
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.2)
                implicitHeight: hex.implicitHeight
                radius: Brand.radiusControl
                color: picker.value
                border.width: 1
                border.color: Brand.border(picker.dark)
            }
            Field {
                id: hex
                Layout.preferredWidth: Kirigami.Units.gridUnit * 7
                font.family: "monospace"
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                maximumLength: 7
                validator: RegularExpressionValidator { regularExpression: /#?[0-9a-fA-F]{0,6}/ }
                Accessible.name: KI18n.i18n("Color code, in hexadecimal")
                onEditingFinished: {
                    const code = text.startsWith("#") ? text : "#" + text
                    if (/^#[0-9a-fA-F]{6}$/.test(code)) {
                        picker.internal = true
                        picker.value = code
                        picker.internal = false
                        picker.syncFromValue()
                        picker.picked(picker.value)
                    } else {
                        text = picker.value.toString()
                    }
                }
            }
            Item { Layout.fillWidth: true }
        }
    }
}
