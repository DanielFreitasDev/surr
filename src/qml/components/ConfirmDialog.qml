import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Diálogo de confirmação: cartão no centro, fundo escurecido, entrada com um
 * leve "crescer". Se a ação é destrutiva (vermelha), o foco começa no
 * Cancelar — Enter por engano nunca apaga; senão, na própria ação, e Enter
 * confirma, como no diálogo do Kirigami de antes. Conteúdo extra (uma lista
 * de escolha, por exemplo) entra como filho.
 */
T.Dialog {
    id: dialog

    property string message
    property string iconName: "edit-delete-symbolic"
    property string confirmText: "Apagar"
    property string confirmTone: "dangerFill"
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    default property alias extra: extraColumn.data

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - Kirigami.Units.gridUnit * 2 : 0, Kirigami.Units.gridUnit * 25)
    modal: true
    focus: true
    // Um passo só: o recuo do topo, o dos lados, o vão até os botões e o
    // recuo de baixo dos botões são o mesmo. O rodapé de um T.Dialog fica
    // colado na borda de baixo, fora do recuo; antes da 0.6 o espaço ia todo
    // para cima dos botões (36 px) e nenhum para baixo, e o botão vermelho
    // encostava na borda (build-design/f5/dialogo-alternativas.png).
    padding: Math.round(Kirigami.Units.gridUnit * 1.2)
    topPadding: padding
    bottomPadding: padding

    implicitHeight: implicitContentHeight + implicitFooterHeight + topPadding + bottomPadding

    onOpened: (confirmTone === "dangerFill" ? cancelButton : confirmButton).forceActiveFocus()

    T.Overlay.modal: Rectangle {
        color: Brand.scrim(dialog.dark)
        Behavior on opacity {
            NumberAnimation { duration: Kirigami.Units.longDuration }
        }
    }

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; to: 0; duration: Kirigami.Units.shortDuration }
        NumberAnimation { property: "scale"; to: 0.97; duration: Kirigami.Units.shortDuration }
    }

    // Degrau "overlay" da escala de elevação: o mais alto dentro da janela.
    background: Kirigami.ShadowedRectangle {
        id: dialogSurface
        radius: Brand.radiusCard + 4
        color: Brand.raised(dialog.dark)
        border.width: 1
        border.color: Brand.border(dialog.dark)
        shadow.size: Brand.shadowShape("overlay", "contact")[1]
        shadow.yOffset: Brand.shadowShape("overlay", "contact")[0]
        shadow.color: Brand.shadowTint("overlay", "contact", dialog.dark)

        ShadowLayer {
            level: "overlay"
            dark: dialog.dark
            surfaceRadius: dialogSurface.radius
        }
        Sheen {
            dark: dialog.dark
            radius: dialogSurface.radius
        }
    }

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Rectangle {
                Layout.alignment: Qt.AlignTop
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.2)
                implicitHeight: implicitWidth
                radius: width / 2
                color: dialog.confirmTone === "dangerFill" ? Brand.dangerSoft(dialog.dark) : Brand.accentSoft(dialog.dark)
                Kirigami.Icon {
                    anchors.centerIn: parent
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    source: dialog.iconName
                    color: dialog.confirmTone === "dangerFill" ? Brand.danger(dialog.dark) : Brand.accent(dialog.dark)
                    isMask: true
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                QQC2.Label {
                    Layout.fillWidth: true
                    text: dialog.title
                    color: Brand.text(dialog.dark)
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeHeading
                    font.bold: true
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: dialog.message
                    color: Brand.text2(dialog.dark)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }
        }
        ColumnLayout {
            id: extraColumn
            Layout.fillWidth: true
            visible: children.length > 0
            spacing: Kirigami.Units.smallSpacing
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + dialog.padding
        RowLayout {
            id: buttons
            anchors.right: parent.right
            anchors.rightMargin: dialog.padding
            anchors.top: parent.top
            spacing: Kirigami.Units.smallSpacing
            ActionButton {
                id: cancelButton
                text: "Cancelar"
                tone: "ghost"
                dark: dialog.dark
                onClicked: dialog.reject()
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
            ActionButton {
                id: confirmButton
                text: dialog.confirmText
                tone: dialog.confirmTone
                dark: dialog.dark
                onClicked: dialog.accept()
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
        }
    }
}
