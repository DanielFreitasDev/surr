/*
 * The multi-line box grows with the text and the page follows the cursor.
 * With a fixed height, the end of the custom words list disappeared without a
 * scroll bar (Daniel's report on 2026-12-01). Without cursor following,
 * test_growsAndFollows fails at "the page scrolled" (seen red).
 */
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtTest
import "../../src/qml/pages"

Item {
    width: 500; height: 300
    QQC2.ScrollView {
        id: sv
        anchors.fill: parent
        contentWidth: availableWidth
        ColumnLayout {
            width: sv.availableWidth
            Item { Layout.preferredHeight: 200 }
            GrowingTextArea { id: box; Layout.minimumHeight: 80; text: "a" }
            Item { Layout.preferredHeight: 400 }
        }
    }
    TestCase {
        name: "GrowingTextArea"; when: windowShown
        function cursorOnScreen() {
            const f = sv.contentItem
            const r = box.mapToItem(f.contentItem, box.cursorRectangle.x, box.cursorRectangle.y)
            return r.y >= f.contentY && r.y + box.cursorRectangle.height <= f.contentY + f.height
        }
        function test_growsAndFollows() {
            const h0 = box.height
            box.forceActiveFocus()
            box.cursorPosition = box.length
            for (let i = 0; i < 30; ++i) { keyClick(Qt.Key_Return); keyClick(Qt.Key_X) }
            wait(200)
            verify(box.height > h0 * 3, "the box grew: " + box.height)
            verify(sv.contentItem.contentY > 0, "the page scrolled")
            verify(cursorOnScreen(), "the cursor is visible")
        }
        function test_minimumHeight() {
            box.text = ""
            wait(100)
            verify(box.height >= 80, "minimum respected: " + box.height)
        }
    }
}
