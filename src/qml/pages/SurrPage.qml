import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * The base of every page: the header (icon in the page gradient, title and a
 * sentence saying what the page is for) and the content scrolling below it, in
 * a centered column of a maximum width that is comfortable to read. The icon
 * and the colors come from the page list of Settings.qml, through the Loader.
 *
 * The child of a ScrollView is bound to availableWidth, never to the window
 * width (see gotcha-scrollview-availablewidth.md): the scroll bar is
 * subtracted from there.
 */
QQC2.ScrollView {
    id: page

    property string title: ""
    property string subtitle: ""
    property string iconName: ""
    property var hue: Brand.hue(0)
    readonly property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property Flickable flickable: contentItem as Flickable
    /// How far the page has scrolled; Settings.qml fades the aurora out as it goes up.
    readonly property real scrollY: flickable ? flickable.contentY : 0
    /// The glow behind the header icon: the center, in page coordinates and
    /// already accounting for the scroll, and the diameter (zero without an
    /// icon). Settings.qml draws it, behind the page and outside its clip (the
    /// reason is there).
    readonly property point glowCenter: Qt.point(
        (flickable ? flickable.x - flickable.contentX : 0) + column.x + body.x + header.x
            + iconHolder.x + iconHolder.width / 2,
        (flickable ? flickable.y : 0) - scrollY + column.y + body.y + header.y
            + iconHolder.y + iconHolder.height / 2)
    readonly property real glowSize: iconName !== "" ? iconHolder.width * 2.4 : 0
    /// The item with focus in the window (the Window attached property tracks it).
    readonly property Item focusedItem: Window.activeFocusItem
    /// Continuous animation allowed: window active, Plasma animating and
    /// someone having used it recently (the `ambient` of Settings.qml, which
    /// sets this).
    property bool ambient: true
    default property alias content: body.data

    /*
     * Scrolls to the control that received focus (Tab, arrows, click). The
     * action bar floats over the end of the page: without this, Tab moved the
     * focus to a control hidden behind it. An item taller than the visible
     * area (the growing box) is left to itself: the GrowingTextArea follows
     * the cursor, and fighting it would make the page jump.
     */
    function revealFocus() {
        const item = focusedItem
        if (!item || !flickable) {
            return
        }
        let inside = false
        for (let p = item.parent; p; p = p.parent) {
            if (p === flickable.contentItem) {
                inside = true
                break
            }
        }
        if (!inside) {
            return
        }
        const top = Kirigami.Units.gridUnit
        const bottom = Kirigami.Units.gridUnit * 6
        const r = item.mapToItem(flickable.contentItem, 0, 0, item.width, item.height)
        if (r.height > flickable.height - top - bottom) {
            return
        }
        const maxY = Math.max(0, flickable.contentHeight - flickable.height)
        if (r.y - top < flickable.contentY) {
            flickable.contentY = Math.max(0, r.y - top)
        } else if (r.y + r.height + bottom > flickable.contentY + flickable.height) {
            flickable.contentY = Math.min(maxY, r.y + r.height + bottom - flickable.height)
        }
    }
    onFocusedItemChanged: Qt.callLater(revealFocus)

    contentWidth: availableWidth
    // The scroll bar is an overlay only: it passes over the right margin of
    // the column and never takes width from the content. The ScrollView of
    // org.kde.desktop subtracts the bar from rightPadding when it appears.
    // With a bar that appears and disappears, this closed a loop: the content
    // overflows, the bar appears, the text wraps narrower, the height changes,
    // the bar disappears, and again. The window hung in an endless polish.
    // Measured in the CI container (DejaVu Sans font), on the App page;
    // tst_componentes.qml proves the width is constant.
    leftPadding: 0
    rightPadding: 0
    bottomPadding: 0
    clip: true
    // Fixed natural size: the Loader provides the width. Letting the implicit
    // size follow the content, which follows availableWidth, closes a binding
    // loop in the ScrollView of org.kde.desktop (measured in the snapshots).
    implicitWidth: Kirigami.Units.gridUnit * 24
    implicitHeight: Kirigami.Units.gridUnit * 20
    // The shadow of the cards (ShadowedRectangle) ignores the clip of the
    // scrollable area and, scrolled out, painted over the footer (measured in
    // the 760×520 snapshots, in the RHI and software renderers). A layer of
    // its own cuts everything at the page edge.
    layer.enabled: true

    T.ScrollBar.vertical: ScrollBarThin {
        parent: page
        x: page.width - width - 2
        y: page.topPadding
        height: page.availableHeight
        dark: page.dark
    }

    ColumnLayout {
        id: column
        width: page.availableWidth
        spacing: 0

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * Brand.contentMaxUnits
            Layout.alignment: Qt.AlignHCenter
            Layout.leftMargin: Math.round(Kirigami.Units.gridUnit * 1.6)
            Layout.rightMargin: Math.round(Kirigami.Units.gridUnit * 1.6)
            // The window title strip, right above, already gives breathing room.
            Layout.topMargin: Math.round(Kirigami.Units.gridUnit * 0.5)
            // Room for the floating action bar, which passes over the end of
            // the page.
            Layout.bottomMargin: Kirigami.Units.gridUnit * 6
            spacing: Kirigami.Units.smallSpacing

            RowLayout {
                id: header
                Layout.fillWidth: true
                Layout.bottomMargin: Kirigami.Units.smallSpacing
                spacing: Math.round(Kirigami.Units.gridUnit * 0.9)

                Item {
                    id: iconHolder
                    Layout.alignment: Qt.AlignTop
                    visible: page.iconName !== ""
                    implicitWidth: Math.round(Kirigami.Units.gridUnit * 3)
                    implicitHeight: implicitWidth

                    Rectangle {
                        id: iconSquare
                        anchors.fill: parent
                        radius: Math.round(width * 0.3)
                        gradient: Gradient {
                            GradientStop { position: 0; color: page.hue[0] }
                            GradientStop { position: 1; color: page.hue[1] }
                        }
                        // Light edge from above, on the inside (the outer one,
                        // translucent white, turned into a grayish ring in the
                        // dark).
                        Sheen {
                            visible: true
                            radius: iconSquare.radius
                            fade: iconSquare.height / 2
                            light: Brand.markSheen
                        }
                        PageGlyph {
                            anchors.centerIn: parent
                            implicitWidth: Kirigami.Units.iconSizes.smallMedium
                            implicitHeight: Kirigami.Units.iconSizes.smallMedium
                            name: page.iconName
                            color: Brand.onAccent
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: Kirigami.Units.smallSpacing

                    QQC2.Label {
                        Layout.fillWidth: true
                        text: page.title
                        color: Brand.text(page.dark)
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeTitle
                        font.bold: true
                        font.letterSpacing: -0.5
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        Accessible.role: Accessible.Heading
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        visible: text !== ""
                        text: Brand.typeset(page.subtitle)
                        color: Brand.text2(page.dark)
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                    }
                }
            }
        }
    }
}
