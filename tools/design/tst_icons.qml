// Icon sheet at the sizes they appear in: the application's (menu, task
// manager, Alt+Tab, notification) and the tray ones, one per state, over the
// theme's background color, the way Plasma loads them (through the KDE
// platform theme, which paints currentColor and the ColorScheme-* classes).
//
// Usage: tools/design/icons.sh <folder> [--source DIR] [--scale 2], which sets
// up the isolated XDG with the tree's icons and runs this sheet in both
// themes. Saves icons-theme-<light|dark>.png in the current folder.
import QtQuick
import QtTest
import org.kde.kirigami as Kirigami

Item {
    id: root
    width: sheet.implicitWidth
    height: sheet.implicitHeight

    // The real sizes: 16 (list menu, notification), 22 and 24 (tray,
    // depending on the panel height), 32 and 48 (task manager, grid menu,
    // Alt+Tab).
    readonly property var sizes: [16, 22, 24, 32, 48]
    readonly property var icons: [
        { name: "br.com.cepify.Surr", label: "app" },
        { name: "audio-input-microphone", label: "done" },
        { name: "media-record", label: "recording" },
        { name: "view-refresh", label: "transcribing" },
        { name: "dialog-warning", label: "error" }
    ]

    Rectangle {
        id: sheet
        // The scheme's window color (the panel's and the menu's in Breeze).
        color: Kirigami.Theme.backgroundColor
        implicitWidth: grid.implicitWidth + 24
        implicitHeight: grid.implicitHeight + 24

        Grid {
            id: grid
            x: 12
            y: 12
            columns: root.sizes.length
            columnSpacing: 16
            rowSpacing: 12
            verticalItemAlignment: Grid.AlignVCenter
            horizontalItemAlignment: Grid.AlignHCenter

            Repeater {
                model: root.icons.length * root.sizes.length
                delegate: Kirigami.Icon {
                    required property int index
                    readonly property int size: root.sizes[index % root.sizes.length]
                    source: root.icons[Math.floor(index / root.sizes.length)].name
                    width: size
                    height: size
                    // No switch animation: the shot is of the settled icon.
                    animated: false
                }
            }
        }
    }

    TestCase {
        name: "Icons"
        when: windowShown

        function test_sheet() {
            wait(300)
            const c = sheet.color
            const dark = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b < 0.5
            const target = root.Window.contentItem ? root.Window.contentItem : root
            grabImage(target).save("icons-theme-" + (dark ? "dark" : "light") + ".png")
        }
    }
}
