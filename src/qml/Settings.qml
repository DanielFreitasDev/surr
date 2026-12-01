import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

/*
 * Configurações. Roda no processo `--settings`, que não liga o layer-shell,
 * então esta é uma janela normal, com decoração e barra de tarefas.
 *
 * Desde a 0.2: navegação lateral, no visual das Configurações do Plasma
 * (Kirigami + FormCard), segue o tema claro ou escuro sozinha. O modelo de
 * rascunho é o de sempre: nada vai para o disco antes do Aplicar ou do OK.
 * Histórico e Arquivo agem na hora; chaves de API têm botão próprio.
 */
Item {
    id: root

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    /// Índice da página aberta; a ferramenta de instantâneos o muda por fora.
    property int currentPage: 0

    readonly property var pages: [
        { key: "transcricao", title: "Transcrição", icon: "audio-input-microphone", source: "pages/PageTranscription.qml" },
        { key: "modelos", title: "Modelos locais", icon: "drive-harddisk", source: "pages/PageModels.qml" },
        { key: "ditado", title: "Ditado", icon: "input-keyboard", source: "pages/PageDictation.qml" },
        { key: "vocabulario", title: "Vocabulário", icon: "accessories-dictionary", source: "pages/PageVocabulary.qml" },
        { key: "pos", title: "Pós-processamento", icon: "tools-wizard", source: "pages/PagePostProcess.qml" },
        { key: "historico", title: "Histórico", icon: "view-history", source: "pages/PageHistory.qml" },
        { key: "arquivo", title: "Arquivo", icon: "document-open", source: "pages/PageFile.qml" },
        { key: "audio", title: "Áudio", icon: "audio-volume-high", source: "pages/PageAudio.qml" },
        { key: "colagem", title: "Colagem", icon: "edit-paste", source: "pages/PagePaste.qml" },
        { key: "aplicativo", title: "Aplicativo", icon: "configure", source: "pages/PageApp.qml" }
    ]

    Component.onCompleted: {
        if (typeof initialPage === "string" && initialPage !== "") {
            for (var i = 0; i < pages.length; ++i) {
                if (pages[i].key === initialPage) currentPage = i
            }
        }
        sidebar.forceActiveFocus()
    }

    Rectangle {
        anchors.fill: parent
        color: Kirigami.Theme.backgroundColor
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: footer.top
        spacing: 0

        // ---- Navegação lateral ------------------------------------------
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: Kirigami.Units.gridUnit * 12
            Kirigami.Theme.colorSet: Kirigami.Theme.View
            Kirigami.Theme.inherit: false
            color: Kirigami.Theme.backgroundColor

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                RowLayout {
                    Layout.margins: Kirigami.Units.largeSpacing
                    spacing: Kirigami.Units.smallSpacing
                    Kirigami.Icon {
                        source: "audio-input-microphone"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                        Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                    }
                    ColumnLayout {
                        spacing: 0
                        Kirigami.Heading { level: 3; text: "Surr" }
                        QQC2.Label {
                            text: "versão " + backend.version
                            opacity: 0.7
                            font: Kirigami.Theme.smallFont
                        }
                    }
                }

                ListView {
                    id: sidebar
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: root.pages
                    currentIndex: root.currentPage
                    keyNavigationEnabled: true
                    activeFocusOnTab: true
                    onCurrentIndexChanged: root.currentPage = currentIndex
                    Accessible.role: Accessible.List
                    Accessible.name: "Seções das configurações"

                    delegate: QQC2.ItemDelegate {
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        highlighted: ListView.isCurrentItem
                        icon.name: modelData.icon
                        text: modelData.title
                        onClicked: {
                            sidebar.currentIndex = index
                            sidebar.forceActiveFocus()
                        }
                        Accessible.name: modelData.title
                    }
                }
            }
        }

        Kirigami.Separator { Layout.fillHeight: true }

        // ---- Página -----------------------------------------------------
        Loader {
            id: pageLoader
            Layout.fillWidth: true
            Layout.fillHeight: true
            // Carrega só a página aberta: a do Histórico, por exemplo, abre o
            // banco; não há por que fazer isso ao abrir a janela em outra.
            source: root.pages[root.currentPage].source
            // O conteúdo da página nunca desenha por cima do rodapé (medido
            // nos instantâneos de 760×520: o cartão vazava por baixo dele).
            clip: true
        }
    }

    // Fundo opaco do rodapé inteiro (mensagem + botões), por cima da página.
    Rectangle {
        anchors.fill: footer
        z: 9
        color: Kirigami.Theme.backgroundColor
    }

    // Barra de status + rodapé fixo.
    ColumnLayout {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: 0
        z: 10

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            visible: backend.statusMessage !== ""
            text: backend.statusMessage
            type: Kirigami.MessageType.Information
            showCloseButton: true
        }

        Kirigami.Separator { Layout.fillWidth: true }

        /*
         * OK | Aplicar | Cancelar, na ordem do estilo da plataforma (medida
         * com um QDialogButtonBox(Ok|Apply|Cancel): o Breeze põe OK, Aplicar,
         * Cancelar da esquerda para a direita).
         *
         * Nada destas páginas vai para o disco antes do Aplicar ou do OK, então
         * Cancelar (e o X da janela) só precisa fechar.
         */
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing

            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.75
                font: Kirigami.Theme.smallFont
                text: backend.dirty ? "Há alterações não aplicadas." : ""
            }
            QQC2.Button {
                text: "OK"
                icon.name: "dialog-ok"
                // applyAndClose, não apply + Qt.quit: sair na mesma linha
                // descarta o aviso ao daemon antes de ele ir para o socket.
                onClicked: backend.applyAndClose()
            }
            QQC2.Button {
                text: "Aplicar"
                icon.name: "dialog-ok-apply"
                // Acende só quando o rascunho difere do gravado, e apaga
                // sozinho se o valor voltar ao que era.
                enabled: backend.dirty
                onClicked: backend.apply()
            }
            QQC2.Button {
                text: "Cancelar"
                icon.name: "dialog-cancel"
                onClicked: Qt.quit()
            }
        }
    }
}
