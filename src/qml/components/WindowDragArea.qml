import QtQuick

/*
 * Area that moves the frameless window. Dragging hands the movement to the
 * compositor (startSystemMove): on Wayland only it can move windows, and so
 * KWin's edge snapping and "drag to the top maximizes" keep working. Double
 * click maximizes or restores, as on the title bar.
 */
Item {
    id: area

    readonly property var win: Window.window

    DragHandler {
        target: null
        onActiveChanged: if (active && area.win) area.win.startSystemMove()
    }
    TapHandler {
        onDoubleTapped: {
            if (!area.win) {
                return
            }
            if (area.win.visibility === Window.Maximized) {
                area.win.showNormal()
            } else {
                area.win.showMaximized()
            }
        }
    }
}
