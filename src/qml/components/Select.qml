import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Choice list (combo). The mouse wheel does not change the value
 * (`wheelEnabled` stays at the template's default of false): it scrolls the
 * page, which is what you want when passing over a combo while scrolling a
 * form — the old NoWheelComboBox swallowed the wheel, and the page stopped scrolling.
 *
 * The list opens right below, in a floating card with a shadow, with the
 * current item marked. Accepts `editable` (a typed model name).
 */
T.ComboBox {
    id: control

    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    hoverEnabled: true
    padding: Math.round(Kirigami.Units.gridUnit * 0.45)
    leftPadding: Math.round(Kirigami.Units.gridUnit * 0.7)
    rightPadding: Math.round(Kirigami.Units.gridUnit * 0.6) + Kirigami.Units.iconSizes.small + spacing
    spacing: Kirigami.Units.smallSpacing
    opacity: enabled ? 1 : 0.5

    delegate: T.ItemDelegate {
        id: option
        required property int index
        readonly property bool current: control.currentIndex === index

        width: ListView.view ? ListView.view.width : implicitWidth
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: Math.max(Math.round(Kirigami.Units.gridUnit * 1.9),
                                 implicitContentHeight + topPadding + bottomPadding)
        hoverEnabled: true
        highlighted: control.highlightedIndex === index
        padding: Kirigami.Units.smallSpacing
        leftPadding: Math.round(Kirigami.Units.gridUnit * 0.6)
        rightPadding: leftPadding

        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing
            QQC2.Label {
                Layout.fillWidth: true
                text: control.textAt(option.index)
                color: option.current ? Brand.accent(control.dark) : Brand.text(control.dark)
                font.bold: option.current
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            Kirigami.Icon {
                visible: option.current
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: Kirigami.Units.iconSizes.small
                source: "object-select-symbolic"
                color: Brand.accent(control.dark)
                isMask: true
            }
        }
        background: Rectangle {
            radius: Brand.radiusSmall
            color: option.down ? Brand.pressed(control.dark)
                 : option.highlighted || option.hovered ? Brand.hover(control.dark)
                 : "transparent"
        }
        Accessible.name: control.textAt(option.index)
    }

    indicator: Kirigami.Icon {
        x: control.width - width - Math.round(Kirigami.Units.gridUnit * 0.6)
        y: Math.round((control.height - height) / 2)
        implicitWidth: Kirigami.Units.iconSizes.small
        implicitHeight: Kirigami.Units.iconSizes.small
        source: "arrow-down-symbolic"
        color: control.popup.visible ? Brand.accent(control.dark) : Brand.text2(control.dark)
        isMask: true
        rotation: control.popup.visible ? 180 : 0
        Behavior on rotation {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }

    // Editable: the real field. Not editable: the label below, which
    // abbreviates with "…" instead of cutting the text in the middle.
    contentItem: T.TextField {
        visible: control.editable
        padding: 0
        text: control.editable ? control.editText : control.displayText
        enabled: control.editable
        autoScroll: control.editable
        readOnly: control.down
        inputMethodHints: control.inputMethodHints
        validator: control.validator
        selectByMouse: control.selectTextByMouse
        font: control.font
        color: Brand.text(control.dark)
        selectionColor: Brand.accentFill(control.dark)
        selectedTextColor: Brand.onAccent
        verticalAlignment: Text.AlignVCenter
    }
    QQC2.Label {
        visible: !control.editable
        x: control.leftPadding
        y: control.topPadding
        width: control.availableWidth
        height: control.availableHeight
        text: control.displayText
        font: control.font
        color: Brand.text(control.dark)
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }

    background: Item {
        implicitWidth: Kirigami.Units.gridUnit * 10
        implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.05)

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: Brand.radiusControl + 3
            color: "transparent"
            border.width: 3
            border.color: Brand.accentSoft(control.dark)
            opacity: control.activeFocus && control.editable ? 1 : 0
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            color: control.editable ? Brand.inset(control.dark) : Brand.raised(control.dark)
            border.width: 1
            border.color: control.popup.visible || (control.editable && control.activeFocus) ? Brand.accent(control.dark)
                        : control.hovered ? Brand.fieldBorderHover(control.dark)
                        : Brand.fieldBorder(control.dark)
            Behavior on border.color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            visible: !control.editable
            color: control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark)
            opacity: control.hovered || control.down ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        FocusRing {
            visible: control.visualFocus && !control.editable
            dark: control.dark
        }
    }

    popup: T.Popup {
        y: control.height + Kirigami.Units.smallSpacing
        width: control.width
        // Fixed ceiling (fits in the 760×520 minimum window); the rest scrolls.
        height: Math.min(implicitHeight, Kirigami.Units.gridUnit * 18)
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
        topMargin: Kirigami.Units.largeSpacing
        bottomMargin: Kirigami.Units.largeSpacing
        padding: Kirigami.Units.smallSpacing
        transformOrigin: Item.Top

        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.shortDuration }
            NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
        exit: Transition {
            NumberAnimation { property: "opacity"; to: 0; duration: Kirigami.Units.shortDuration }
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0
            spacing: 2
            T.ScrollBar.vertical: ScrollBarThin {
                dark: control.dark
            }
        }

        // "floating" step of the elevation scale (like the notice and the
        // action bar): contact here, ambient underneath, thin line of light in dark.
        background: Kirigami.ShadowedRectangle {
            id: popupSurface
            radius: Brand.radiusControl + 2
            color: Brand.raised(control.dark)
            border.width: 1
            border.color: Brand.border(control.dark)
            shadow.size: Brand.shadowShape("floating", "contact")[1]
            shadow.yOffset: Brand.shadowShape("floating", "contact")[0]
            shadow.color: Brand.shadowTint("floating", "contact", control.dark)

            ShadowLayer {
                level: "floating"
                dark: control.dark
                surfaceRadius: popupSurface.radius
            }
            Sheen {
                dark: control.dark
                radius: popupSurface.radius
            }
        }
    }

    Accessible.name: displayText
}
