import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Controle segmentado: poucas opções lado a lado, todas à vista, e uma
 * "pílula" que desliza até a escolhida. Melhor que combo quando são 2 a 4
 * opções curtas: a escolha atual e as alternativas se leem sem abrir nada.
 *
 * `options` é uma lista de { value, label }; `value` é o valor atual.
 * Clicar emite `activated(value)` — quem grava é a página, como nos combos.
 */
Item {
    id: segmented

    property var options: []
    property var value
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property int currentIndex: {
        for (let i = 0; i < options.length; ++i) {
            if (options[i].value === value) {
                return i
            }
        }
        return -1
    }
    signal activated(var value)

    // Setas andam entre as opções e já escolhem, como num grupo de botões de
    // opção; o foco vai junto, com anel (é teclado).
    function step(from: int, delta: int) {
        const to = Math.max(0, Math.min(options.length - 1, from + delta))
        if (to === from) {
            return
        }
        activated(options[to].value)
        const next = repeater.itemAt(to)
        if (next) {
            next.forceActiveFocus(Qt.TabFocusReason)
        }
    }

    Layout.fillWidth: true
    implicitWidth: row.implicitWidth + 8
    implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.05)
    opacity: enabled ? 1 : 0.5

    Accessible.role: Accessible.Grouping

    Rectangle {
        anchors.fill: parent
        radius: Brand.radiusControl
        color: Brand.inset(segmented.dark)
        border.width: 1
        border.color: Brand.border(segmented.dark)
    }

    // A pílula da opção escolhida, que desliza de uma para outra.
    Kirigami.ShadowedRectangle {
        // `count` entra na conta para a ligação se refazer quando o Repeater
        // termina de criar os botões (itemAt sozinho não avisa).
        readonly property Item target: repeater.count > 0 && segmented.currentIndex >= 0
                                       ? repeater.itemAt(segmented.currentIndex) : null
        visible: target !== null
        x: target ? row.x + target.x : 0
        y: 3
        width: target ? target.width : 0
        height: segmented.height - 6
        radius: Brand.radiusControl - 3
        color: Brand.raised(segmented.dark)
        border.width: segmented.dark ? 1 : 0
        border.color: Brand.border(segmented.dark)
        shadow.size: segmented.dark ? 6 : 8
        shadow.yOffset: 1
        shadow.color: Brand.shadow(segmented.dark)

        Behavior on x {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
        Behavior on width {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 3
        spacing: 2

        Repeater {
            id: repeater
            model: segmented.options

            delegate: T.AbstractButton {
                id: option
                required property var modelData
                required property int index
                readonly property bool selected: index === segmented.currentIndex

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                hoverEnabled: true
                // Uma parada de Tab só, na opção escolhida; as outras, pelas
                // setas (o mesmo de um combo, que era o controle de antes).
                focusPolicy: selected || (segmented.currentIndex < 0 && index === 0) ? Qt.StrongFocus : Qt.ClickFocus
                text: modelData.label
                onClicked: segmented.activated(modelData.value)
                Keys.onLeftPressed: segmented.step(index, -1)
                Keys.onRightPressed: segmented.step(index, 1)

                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing
                    Item { Layout.fillWidth: true }
                    QQC2.Label {
                        Layout.maximumWidth: option.width - Kirigami.Units.largeSpacing * 2
                        text: option.text
                        color: option.selected ? Brand.text(segmented.dark)
                             : option.hovered ? Brand.text(segmented.dark) : Brand.text2(segmented.dark)
                        font.bold: option.selected
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                    Item { Layout.fillWidth: true }
                }
                background: Item {
                    Rectangle {
                        anchors.fill: parent
                        radius: Brand.radiusControl - 3
                        color: Brand.hover(segmented.dark)
                        opacity: option.hovered && !option.selected ? 1 : 0
                        Behavior on opacity {
                            NumberAnimation { duration: Kirigami.Units.shortDuration }
                        }
                    }
                    FocusRing {
                        visible: option.visualFocus
                        inset: 0
                        baseRadius: Brand.radiusControl - 3
                        dark: segmented.dark
                    }
                }

                Accessible.role: Accessible.RadioButton
                Accessible.name: text
                Accessible.checkable: true
                Accessible.checked: selected
            }
        }
    }
}
