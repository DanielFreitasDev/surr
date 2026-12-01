import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

/*
 * Modelos locais: o que está baixado, o que dá para baixar e qual usar.
 * Quem baixa é o daemon, então fechar a janela não interrompe um download;
 * o modelo escolhido, o acelerador e o descarregamento seguem o rascunho
 * (Aplicar/OK) como o resto da janela.
 */
SurrPage {
    title: "Modelos locais"
    subtitle: "Transcrição neste computador, sem internet: o áudio nunca sai da máquina."

    FormCard.FormHeader { title: "Modelo em uso" }
    FormCard.FormCard {
        NoWheelComboBox {
            id: modelCombo
            text: "Modelo"
            textRole: "name"
            valueRole: "id"
            model: models.entries.filter(function (e) { return e.state === "ready" })
            displayText: currentIndex < 0 ? "Nenhum modelo baixado" : currentText
            function sync() { currentIndex = indexOfValue(backend.v("Local/model", backend.revision)) }
            Component.onCompleted: sync()
            onModelChanged: sync()
            onActivated: backend.setV("Local/model", currentValue)
            description: "Só aparecem os modelos baixados e conferidos. Para usar, escolha \"Local\" na página Transcrição."
        }
        FormCard.FormDelegateSeparator {}
        NoWheelComboBox {
            text: "Acelerador"
            textRole: "label"
            valueRole: "id"
            model: [
                { id: "auto", label: "Automático (placa de vídeo dedicada, senão processador)" },
                { id: "gpu", label: "Placa de vídeo" },
                { id: "cpu", label: "Processador" }
            ]
            Component.onCompleted: currentIndex = indexOfValue(backend.v("Local/accelerator", 0))
            onActivated: backend.setV("Local/accelerator", currentValue)
            description: "Se a placa de vídeo falhar, o surr repete no processador e avisa."
        }
        FormCard.FormDelegateSeparator { visible: models.devices.length > 1 }
        NoWheelComboBox {
            visible: models.devices.length > 1
            text: "Placa de vídeo"
            textRole: "name"
            valueRole: "uuid"
            model: [{ uuid: "", name: "A de mais memória (padrão)" }].concat(models.devices)
            Component.onCompleted: currentIndex = Math.max(0, indexOfValue(backend.v("Local/gpuDevice", 0)))
            onActivated: backend.setV("Local/gpuDevice", currentValue)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Descarregar da memória depois de (minutos parado; 0 = logo após cada ditado)"
            from: 0; to: 240
            value: backend.v("Local/unloadMinutes", backend.revision)
            onValueChanged: backend.setV("Local/unloadMinutes", value)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            icon.name: "media-playback-start"
            text: models.testing ? "Testando…" : "Testar com o clipe de exemplo"
            enabled: !models.testing && modelCombo.currentIndex >= 0
            description: models.testResult !== "" ? models.testResult
                       : "Carrega o modelo escolhido, com o acelerador escolhido, e transcreve 7 s de português."
            onClicked: models.test()
        }
    }

    FormCard.FormHeader { title: "Catálogo" }
    FormCard.FormCard {
        Repeater {
            model: models.entries
            delegate: ColumnLayout {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 0
                FormCard.FormDelegateSeparator { visible: index > 0 }
                FormCard.AbstractFormDelegate {
                    Layout.fillWidth: true
                    background: null
                    contentItem: ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing
                        RowLayout {
                            Layout.fillWidth: true
                            QQC2.Label {
                                Layout.fillWidth: true
                                text: modelData.name + (modelData.isDefault ? "  · recomendado" : "")
                                font.bold: true
                                wrapMode: Text.Wrap
                            }
                            QQC2.Label {
                                text: {
                                    switch (modelData.state) {
                                    case "ready": return "Baixado"
                                    case "downloading": return "Baixando " + Math.round(modelData.progress * 100) + "%"
                                    case "verifying": return "Conferindo…"
                                    case "corrupt": return "Arquivo corrompido"
                                    default: return modelData.size
                                    }
                                }
                                color: modelData.state === "corrupt" ? Kirigami.Theme.negativeTextColor
                                     : modelData.state === "ready" ? Kirigami.Theme.positiveTextColor
                                     : Kirigami.Theme.textColor
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: modelData.description
                            wrapMode: Text.Wrap
                            opacity: 0.8
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            visible: !modelData.custom
                            text: modelData.size + " · " + modelData.languages
                                  + (modelData.wer ? " · erro: " + modelData.wer : "")
                                  + (modelData.recommendedCpu ? " · bom também no processador" : "")
                            wrapMode: Text.Wrap
                            font: Kirigami.Theme.smallFont
                            opacity: 0.7
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            visible: !modelData.custom && modelData.license !== undefined
                            text: "Licença " + modelData.license + (modelData.attribution ? " · " + modelData.attribution : "")
                            wrapMode: Text.Wrap
                            font: Kirigami.Theme.smallFont
                            opacity: 0.7
                        }
                        QQC2.ProgressBar {
                            Layout.fillWidth: true
                            visible: modelData.state === "downloading"
                            value: modelData.progress
                        }
                        RowLayout {
                            QQC2.Button {
                                visible: !modelData.custom && (modelData.state === "absent" || modelData.state === "corrupt")
                                text: "Baixar"
                                icon.name: "download"
                                onClicked: models.download(modelData.id)
                            }
                            QQC2.Button {
                                visible: modelData.state === "downloading"
                                text: "Cancelar"
                                icon.name: "dialog-cancel"
                                onClicked: models.cancelDownload(modelData.id)
                            }
                            QQC2.Button {
                                visible: modelData.state === "ready" || modelData.state === "corrupt"
                                text: "Apagar"
                                icon.name: "edit-delete"
                                onClicked: { confirmDelete.modelId = modelData.id; confirmDelete.modelName = modelData.name; confirmDelete.open() }
                            }
                        }
                    }
                }
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormTextDelegate {
            text: ""
            description: models.benchNote
        }
    }

    Kirigami.PromptDialog {
        id: confirmDelete
        property string modelId
        property string modelName
        title: "Apagar o modelo?"
        subtitle: "\"" + modelName + "\" sai do disco. Para usar de novo, será preciso baixar outra vez."
        standardButtons: Kirigami.Dialog.Yes | Kirigami.Dialog.Cancel
        onAccepted: models.remove(modelId)
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
