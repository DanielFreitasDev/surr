import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * The capsule's wave bars, as in the README banner: coral → orchid →
 * turquoise gradient and heights that breathe out of phase while
 * `running`. When stopped, it stays in the banner's drawing.
 */
Item {
    id: wave

    property bool running: false
    property int bars: 12
    readonly property real barWidth: Math.max(2, Math.round(Kirigami.Units.gridUnit * 0.17))
    readonly property real gap: Math.max(2, Math.round(Kirigami.Units.gridUnit * 0.13))
    // Profile of the bars in the banner (relative heights), repeated if needed.
    readonly property var rest: [0.50, 0.67, 0.83, 0.58, 0.92, 0.75, 1.0, 0.75, 0.92, 0.58, 0.83, 0.67, 0.50, 0.42]

    implicitWidth: bars * barWidth + (bars - 1) * gap
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.2)

    Row {
        anchors.verticalCenter: parent.verticalCenter
        spacing: wave.gap

        Repeater {
            model: wave.bars
            delegate: Rectangle {
                id: bar
                required property int index
                property real level: wave.rest[index % wave.rest.length]

                anchors.verticalCenter: parent.verticalCenter
                width: wave.barWidth
                height: Math.max(width, wave.height * level)
                radius: width / 2
                color: Brand.waveColor(index / Math.max(1, wave.bars - 1))

                SequentialAnimation on level {
                    running: wave.running
                    loops: Animation.Infinite
                    // Each bar's own phase: they all start together, but
                    // with different durations, and soon drift apart.
                    NumberAnimation {
                        to: 0.30 + ((bar.index * 37) % 23) / 60
                        duration: 420 + (bar.index * 53) % 260
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation {
                        to: 0.85 + ((bar.index * 29) % 11) / 75
                        duration: 380 + (bar.index * 71) % 300
                        easing.type: Easing.InOutSine
                    }
                }
            }
        }
    }

    Accessible.ignored: true
}
