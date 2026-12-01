/*
 * A caixa de várias linhas cresce com o texto e a página acompanha o cursor.
 * Com altura fixa, o fim da lista de palavras personalizadas sumia sem barra
 * de rolagem (relato do Daniel em 2026-12-01). Sem o acompanhamento do cursor,
 * test_cresceEAcompanha falha em "a página rolou" (visto vermelho).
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
        function cursorNaTela() {
            const f = sv.contentItem
            const r = box.mapToItem(f.contentItem, box.cursorRectangle.x, box.cursorRectangle.y)
            return r.y >= f.contentY && r.y + box.cursorRectangle.height <= f.contentY + f.height
        }
        function test_cresceEAcompanha() {
            const h0 = box.height
            box.forceActiveFocus()
            box.cursorPosition = box.length
            for (let i = 0; i < 30; ++i) { keyClick(Qt.Key_Return); keyClick(Qt.Key_X) }
            wait(200)
            verify(box.height > h0 * 3, "a caixa cresceu: " + box.height)
            verify(sv.contentItem.contentY > 0, "a página rolou")
            verify(cursorNaTela(), "o cursor está visível")
        }
        function test_alturaMinima() {
            box.text = ""
            wait(100)
            verify(box.height >= 80, "mínimo respeitado: " + box.height)
        }
    }
}
