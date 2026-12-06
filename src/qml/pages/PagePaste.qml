import QtQuick
import org.kde.ki18n
import "../components"

SurrPage {
    id: page
    title: KI18n.i18n("Paste")
    subtitle: KI18n.i18n("The text always goes to the clipboard; here you decide whether it is also pasted where the cursor was.")

    SectionTitle { title: KI18n.i18n("Automatic paste") }
    Card {
        SwitchRow {
            iconName: "edit-paste-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("Paste automatically where the cursor is")
            checked: backend.autoPaste
            onToggled: backend.autoPaste = checked
        }
        SwitchRow {
            iconName: "utilities-terminal-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("Use Ctrl+Shift+V (paste in terminals)")
            enabled: backend.autoPaste
            checked: backend.terminalPaste
            onToggled: backend.terminalPaste = checked
        }
        SwitchRow {
            iconName: "insert-text-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("Append a space at the end of the text")
            description: KI18n.i18n("Useful for dictating consecutive sentences without joining the last word to the next.")
            checked: backend.v("Text/trailingSpace", backend.revision)
            onToggled: backend.setV("Text/trailingSpace", checked)
        }
    }

    SectionTitle { title: KI18n.i18n("Permission") }
    Card {
        ActionRow {
            iconName: "lock-symbolic"
            tint: page.hue[1]
            text: KI18n.i18nc("@action:button", "Authorize…")
            description: KI18n.i18n("Automatic paste uses the system portal. The authorization is requested once and is kept.")
            onClicked: backend.authorizePaste()
        }
    }
}
