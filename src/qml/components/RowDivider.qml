import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Hairline between the rows of a card. It only appears when there is another
 * visible row before this one: rows that disappear depending on the choice
 * (the address of the own server, for example) leave no stray or missing
 * hairline. This used to be an explicit separator with the same condition repeated.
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
            // Repeater and spacers are visible items with no height: they do not count.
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
