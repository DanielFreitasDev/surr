import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components/Brand.js" as Brand

/*
 * Caixa de várias linhas que cresce com o texto. Com altura fixa, a lista de
 * palavras personalizadas passava do limite e o fim sumia, sem barra de
 * rolagem (relato do Daniel em 2026-12-01). Barra dentro da caixa também não
 * serve: a página já rola, e um rolador dentro do outro prende a roda do mouse
 * (o mesmo cuidado dos combos). Quem chama dá só a altura mínima
 * (Layout.minimumHeight); quem rola é a página, e ela acompanha o cursor.
 *
 * O visual é o dos campos da janela (Field.qml): fundo um degrau abaixo do
 * cartão, borda com contraste de 3:1 e halo no acento com o foco.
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

    // Ao digitar no fim de uma lista comprida, a caixa cresce para baixo da
    // área visível; sem isto, o cursor sumia da tela enquanto se digita.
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
    // callLater: o cursor anda antes de a página recalcular a altura nova.
    onCursorRectangleChanged: if (activeFocus) Qt.callLater(revealCursor)
    onActiveFocusChanged: if (activeFocus) Qt.callLater(revealCursor)
}
