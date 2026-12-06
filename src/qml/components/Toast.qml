import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "Brand.js" as Brand

/*
 * Status message ("Settings applied.", "Connection OK…") in a floating card
 * that rises from the footer. It stays until it is closed or replaced by
 * another — like the message bar from before —, and closing clears the
 * message in the backend, so the same sentence can appear again later.
 */
Item {
    id: toast

    property string text
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    property real maximumWidth: Kirigami.Units.gridUnit * 30
    // The text on display: it does not vanish while the card fades away.
    property string shown
    readonly property bool active: text !== ""
    signal dismissed()

    onTextChanged: if (text !== "") shown = text
    Component.onCompleted: if (text !== "") shown = text

    implicitWidth: Math.min(maximumWidth, row.implicitWidth + Kirigami.Units.largeSpacing * 2)
    implicitHeight: row.implicitHeight + Kirigami.Units.largeSpacing * 1.6
    visible: opacity > 0
    opacity: active ? 1 : 0

    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
    }
    transform: Translate {
        y: toast.active ? 0 : Kirigami.Units.gridUnit * 0.8
        Behavior on y {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }

    Kirigami.ShadowedRectangle {
        anchors.fill: parent
        radius: Brand.radiusCard
        color: Brand.raised(toast.dark)
        border.width: 1
        border.color: Brand.border(toast.dark)
        // "floating" step of the elevation scale: contact here, ambient
        // underneath, thin line of light on top in dark.
        shadow.size: Brand.shadowShape("floating", "contact")[1]
        shadow.yOffset: Brand.shadowShape("floating", "contact")[0]
        shadow.color: Brand.shadowTint("floating", "contact", toast.dark)

        ShadowLayer {
            level: "floating"
            dark: toast.dark
            surfaceRadius: Brand.radiusCard
        }
        Sheen {
            dark: toast.dark
            radius: Brand.radiusCard
        }
    }

    RowLayout {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.largeSpacing

        Rectangle {
            implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.4)
            implicitHeight: implicitWidth
            radius: width / 2
            gradient: Gradient {
                GradientStop { position: 0; color: Brand.violetSoft }
                GradientStop { position: 1; color: Brand.violetDeep }
            }
            Kirigami.Icon {
                anchors.centerIn: parent
                implicitWidth: Math.round(Kirigami.Units.iconSizes.small * 0.8)
                implicitHeight: implicitWidth
                source: "data-information"
                color: Brand.onAccent
                isMask: true
            }
        }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.maximumWidth: toast.maximumWidth - Kirigami.Units.gridUnit * 4
            text: toast.shown
            color: Brand.text(toast.dark)
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        IconButton {
            icon.name: "window-close-symbolic"
            tip: KI18n.i18n("Close the message")
            dark: toast.dark
            onClicked: toast.dismissed()
        }
    }

    Accessible.role: Accessible.AlertMessage
    Accessible.name: shown
}
