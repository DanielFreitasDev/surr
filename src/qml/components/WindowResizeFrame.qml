import QtQuick

/*
 * The edges that resize the frameless window: a thin strip on each side and
 * a square on each corner, with the right cursor. Resizing belongs to the
 * compositor (startSystemResize), like moving. A plain click passes through
 * to whatever is underneath: only the drag becomes a resize.
 */
Item {
    id: resizeFrame

    property real edge: 6
    property real corner: 14

    component Handle: Item {
        id: handle
        required property int edges
        required property int cursor
        readonly property var win: Window.window
        HoverHandler {
            cursorShape: handle.cursor
        }
        DragHandler {
            target: null
            onActiveChanged: if (active && handle.win) handle.win.startSystemResize(handle.edges)
        }
    }

    Handle {
        edges: Qt.TopEdge
        cursor: Qt.SizeVerCursor
        x: resizeFrame.corner
        width: resizeFrame.width - resizeFrame.corner * 2
        height: resizeFrame.edge
    }
    Handle {
        edges: Qt.BottomEdge
        cursor: Qt.SizeVerCursor
        x: resizeFrame.corner
        y: resizeFrame.height - height
        width: resizeFrame.width - resizeFrame.corner * 2
        height: resizeFrame.edge
    }
    Handle {
        edges: Qt.LeftEdge
        cursor: Qt.SizeHorCursor
        y: resizeFrame.corner
        width: resizeFrame.edge
        height: resizeFrame.height - resizeFrame.corner * 2
    }
    Handle {
        edges: Qt.RightEdge
        cursor: Qt.SizeHorCursor
        x: resizeFrame.width - width
        y: resizeFrame.corner
        width: resizeFrame.edge
        height: resizeFrame.height - resizeFrame.corner * 2
    }
    Handle {
        edges: Qt.TopEdge | Qt.LeftEdge
        cursor: Qt.SizeFDiagCursor
        width: resizeFrame.corner
        height: resizeFrame.corner
    }
    Handle {
        edges: Qt.TopEdge | Qt.RightEdge
        cursor: Qt.SizeBDiagCursor
        x: resizeFrame.width - width
        width: resizeFrame.corner
        height: resizeFrame.corner
    }
    Handle {
        edges: Qt.BottomEdge | Qt.LeftEdge
        cursor: Qt.SizeBDiagCursor
        y: resizeFrame.height - height
        width: resizeFrame.corner
        height: resizeFrame.corner
    }
    Handle {
        edges: Qt.BottomEdge | Qt.RightEdge
        cursor: Qt.SizeFDiagCursor
        x: resizeFrame.width - width
        y: resizeFrame.height - height
        width: resizeFrame.corner
        height: resizeFrame.corner
    }
}
