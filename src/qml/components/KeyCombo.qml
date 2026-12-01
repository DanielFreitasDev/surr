import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Um atalho desenhado tecla por tecla: "Ctrl+Alt+D" vira três teclas e
 * "Ctrl++" vira Ctrl e "+" (o "+" que é tecla não é separador). De várias
 * alternativas ("Pause, Meta+D"), mostra a primeira.
 */
Row {
    id: combo

    property string shortcut
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    function keys(text: string): list<string> {
        const first = text.split(", ")[0]
        const result = []
        let current = ""
        for (let i = 0; i < first.length; ++i) {
            const ch = first[i]
            if (ch === "+" && current.trim() !== "") {
                result.push(current.trim())
                current = ""
            } else {
                current += ch
            }
        }
        if (current.trim() !== "") {
            result.push(current.trim())
        }
        return result
    }

    spacing: Kirigami.Units.smallSpacing

    Repeater {
        model: combo.keys(combo.shortcut)
        delegate: Keycap {
            required property string modelData
            text: modelData
            dark: combo.dark
        }
    }

    Accessible.role: Accessible.StaticText
    Accessible.name: shortcut
}
