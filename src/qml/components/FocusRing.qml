import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Keyboard focus ring: 2 px in the accent, outline visible over the
 * gradient too (WCAG 2.4.7). Appears only with focus that came from the
 * keyboard (`visualFocus` of whoever uses it), never after a click.
 */
Rectangle {
    id: ring

    /// Positive draws inward; negative, outward.
    property real inset: -3
    property real baseRadius: Brand.radiusControl
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    anchors.fill: parent
    anchors.margins: inset
    radius: Math.max(0, baseRadius - inset)
    color: "transparent"
    border.width: 2
    border.color: Brand.accent(dark)
}
