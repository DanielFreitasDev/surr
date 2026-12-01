import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Filete entre as linhas de um cartão. Só aparece quando há outra linha
 * visível antes desta: linhas que somem conforme a escolha (o endereço do
 * servidor próprio, por exemplo) não deixam filete sobrando nem faltando.
 * Antes isso era um separador explícito com a mesma condição repetida.
 */
Rectangle {
    id: line

    required property Item row
    readonly property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    objectName: "rowDivider"

    visible: {
        const siblings = row.parent ? row.parent.children : []
        for (let i = 0; i < siblings.length; ++i) {
            const sibling = siblings[i]
            if (sibling === row) {
                return false
            }
            // Repeater e espaçadores são itens visíveis sem altura: não contam.
            if (sibling.visible && sibling.implicitHeight > 0) {
                return true
            }
        }
        return false
    }
    x: Kirigami.Units.gridUnit
    width: row.width - x - Kirigami.Units.gridUnit
    height: 1
    color: Brand.divider(dark)
}
