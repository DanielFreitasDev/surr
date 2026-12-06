import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components/Brand.js" as Brand

/*
 * A multi-line box that grows with the text. With a fixed height, the list of
 * custom words went past the limit and the end disappeared, without a scroll
 * bar (report from Daniel on 2026-12-01). A bar inside the box does not work
 * either: the page already scrolls, and one scroller inside another traps the
 * mouse wheel (the same care as the combos). The caller gives only the minimum
 * height (Layout.minimumHeight); the page does the scrolling, and it follows
 * the cursor.
 *
 * The look is that of the window fields (Field.qml): background one step below
 * the card, border with 3:1 contrast and an accent halo with focus.
 */
QQC2.TextArea {
    id: area

    readonly property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    wrapMode: TextEdit.Wrap
    hoverEnabled: true
    padding: Math.round(Kirigami.Units.gridUnit * 0.6)
    color: Brand.text(dark)
    selectionColor: Brand.accentFill(dark)
    selectedTextColor: Brand.onAccent
    placeholderTextColor: Brand.text3(dark)

    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: Brand.radiusControl + 3
            color: "transparent"
            border.width: 3
            border.color: Brand.accentSoft(area.dark)
            opacity: area.activeFocus ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            color: Brand.inset(area.dark)
            border.width: 1
            border.color: area.activeFocus ? Brand.accent(area.dark)
                        : area.hovered ? Brand.fieldBorderHover(area.dark)
                        : Brand.fieldBorder(area.dark)
            Behavior on border.color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
    }

    // When typing at the end of a long list, the box grows below the visible
    // area; without this, the cursor disappeared from the screen while typing.
    function pageFlickable(): Flickable {
        for (let item = area.parent; item; item = item.parent) {
            const flick = item as Flickable
            if (flick) {
                return flick
            }
        }
        return null
    }

    function revealCursor() {
        const flick = pageFlickable()
        if (!flick || flick.contentHeight <= flick.height) {
            return
        }
        const margin = Kirigami.Units.gridUnit
        const r = area.mapToItem(flick.contentItem, area.cursorRectangle.x, area.cursorRectangle.y,
                                 area.cursorRectangle.width, area.cursorRectangle.height)
        const maxY = flick.contentHeight - flick.height
        if (r.y - margin < flick.contentY) {
            flick.contentY = Math.max(0, r.y - margin)
        } else if (r.y + r.height + margin > flick.contentY + flick.height) {
            flick.contentY = Math.min(maxY, r.y + r.height + margin - flick.height)
        }
    }
    // callLater: the cursor moves before the page recalculates the new height.
    onCursorRectangleChanged: if (activeFocus) Qt.callLater(revealCursor)
    onActiveFocusChanged: if (activeFocus) Qt.callLater(revealCursor)
}
