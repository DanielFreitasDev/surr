import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "Brand.js" as Brand

/*
 * Confirmation dialog: a card in the center, darkened backdrop, entering with
 * a slight "grow". If the action is destructive (red), focus starts on
 * Cancel — Enter pressed by mistake never deletes; otherwise, on the action
 * itself, and Enter confirms, as in the Kirigami dialog from before. Extra
 * content (a choice list, for example) goes in as a child.
 */
T.Dialog {
    id: dialog

    property string message
    property string iconName: "edit-delete-symbolic"
    property string confirmText: KI18n.i18nc("@action:button", "Delete")
    property string confirmTone: "dangerFill"
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    default property alias extra: extraColumn.data

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - Kirigami.Units.gridUnit * 2 : 0, Kirigami.Units.gridUnit * 25)
    modal: true
    focus: true
    // A single step: the top inset, the side inset, the gap down to the
    // buttons and the inset below the buttons are all the same. A T.Dialog
    // footer sits flush against the bottom edge, outside the inset; before
    // 0.7 all the space went above the buttons (36 px) and none below, and
    // the red button touched the edge (build-design/f5/dialogo-alternativas.png).
    padding: Math.round(Kirigami.Units.gridUnit * 1.2)
    topPadding: padding
    bottomPadding: padding

    implicitHeight: implicitContentHeight + implicitFooterHeight + topPadding + bottomPadding

    onOpened: (confirmTone === "dangerFill" ? cancelButton : confirmButton).forceActiveFocus()

    T.Overlay.modal: Rectangle {
        color: Brand.scrim(dialog.dark)
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.longDuration }
        }
    }

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; to: 0; duration: Kirigami.Units.shortDuration }
        NumberAnimation { property: "scale"; to: 0.97; duration: Kirigami.Units.shortDuration }
    }

    // "overlay" step of the elevation scale: the highest inside the window.
    background: Kirigami.ShadowedRectangle {
        id: dialogSurface
        radius: Brand.radiusCard + 4
        color: Brand.raised(dialog.dark)
        border.width: 1
        border.color: Brand.border(dialog.dark)
        shadow.size: Brand.shadowShape("overlay", "contact")[1]
        shadow.yOffset: Brand.shadowShape("overlay", "contact")[0]
        shadow.color: Brand.shadowTint("overlay", "contact", dialog.dark)

        ShadowLayer {
            level: "overlay"
            dark: dialog.dark
            surfaceRadius: dialogSurface.radius
        }
        Sheen {
            dark: dialog.dark
            radius: dialogSurface.radius
        }
    }

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Rectangle {
                Layout.alignment: Qt.AlignTop
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.2)
                implicitHeight: implicitWidth
                radius: width / 2
                color: dialog.confirmTone === "dangerFill" ? Brand.dangerSoft(dialog.dark) : Brand.accentSoft(dialog.dark)
                Kirigami.Icon {
                    anchors.centerIn: parent
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    source: dialog.iconName
                    color: dialog.confirmTone === "dangerFill" ? Brand.danger(dialog.dark) : Brand.accent(dialog.dark)
                    isMask: true
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                QQC2.Label {
                    Layout.fillWidth: true
                    text: dialog.title
                    color: Brand.text(dialog.dark)
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeHeading
                    font.bold: true
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: dialog.message
                    color: Brand.text2(dialog.dark)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }
        }
        ColumnLayout {
            id: extraColumn
            Layout.fillWidth: true
            visible: children.length > 0
            spacing: Kirigami.Units.smallSpacing
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + dialog.padding
        RowLayout {
            id: buttons
            anchors.right: parent.right
            anchors.rightMargin: dialog.padding
            anchors.top: parent.top
            spacing: Kirigami.Units.smallSpacing
            ActionButton {
                id: cancelButton
                text: KI18n.i18nc("@action:button", "Cancel")
                tone: "ghost"
                dark: dialog.dark
                onClicked: dialog.reject()
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
            ActionButton {
                id: confirmButton
                text: dialog.confirmText
                tone: dialog.confirmTone
                dark: dialog.dark
                onClicked: dialog.accept()
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
        }
    }
}
