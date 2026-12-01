import QtQuick

/*
 * Área que move a janela sem moldura. Arrastar entrega o movimento ao
 * compositor (startSystemMove): no Wayland só ele pode mover janelas, e assim
 * o encaixe nas bordas e o "arrastar ao topo maximiza" do KWin continuam
 * valendo. Clique duplo maximiza ou restaura, como na barra de título.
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
