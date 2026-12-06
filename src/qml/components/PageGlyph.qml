import QtQuick
import org.kde.kirigami as Kirigami

/*
 * A page's icon (sidebar and header), in the requested color on both
 * renderers.
 *
 * Breeze symbolic icons carry the theme's color class and are recolored when
 * rasterized: that also works in software. "media-record" (the Capsule dot)
 * is the exception: Breeze writes the red #da4453 into the SVG, and only
 * shader tinting (`isMask`, GPU) recolors it. In software it came out red in
 * the sidebar and red on orange in the header (finding A14,
 * `build-design/aud/icone-capsula-sw-gpu.png`). For it, the same drawing (a
 * disc of radius 6 in a 16 square) is made here, with an even diameter so it
 * lands centered on the grid.
 */
Item {
    id: root

    /// The icon name in the theme.
    property string name: ""
    property color color: Kirigami.Theme.textColor

    readonly property bool dot: name === "media-record-symbolic"

    implicitWidth: Kirigami.Units.iconSizes.small
    implicitHeight: implicitWidth

    Kirigami.Icon {
        anchors.fill: parent
        visible: !root.dot
        source: root.dot ? "" : root.name
        color: root.color
        isMask: true
    }

    Rectangle {
        anchors.centerIn: parent
        visible: root.dot
        width: 2 * Math.round(Math.min(root.width, root.height) * 6 / 16)
        height: width
        radius: width / 2
        color: root.color
    }
}
