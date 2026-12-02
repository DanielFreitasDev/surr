import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * Modelos locais: o que está baixado, o que dá para baixar e qual usar.
 * Quem baixa é o daemon, então fechar a janela não interrompe um download;
 * o modelo escolhido, o acelerador e o descarregamento seguem o rascunho
 * (Aplicar/OK) como o resto da janela.
 */
SurrPage {
    id: page
    title: "Modelos locais"
    subtitle: "Transcrição neste computador, sem internet: o áudio nunca sai da máquina."

    SectionTitle { title: "Modelo em uso" }
    Card {
        SettingRow {
            title: "Modelo"
            description: "Só aparecem os modelos baixados e conferidos. Para usar, escolha \"Local\" na página Transcrição."
            below: Select {
                id: modelCombo
                textRole: "name"
                valueRole: "id"
                model: models.entries.filter(function (e) { return e.state === "ready" })
                displayText: currentIndex < 0 ? "Nenhum modelo baixado" : currentText
                function sync() { currentIndex = indexOfValue(backend.v("Local/model", backend.revision)) }
                Component.onCompleted: sync()
                onModelChanged: sync()
                onActivated: backend.setV("Local/model", currentValue)
                Accessible.name: "Modelo"
            }
        }
        SettingRow {
            title: "Acelerador"
            description: {
                const a = backend.v("Local/accelerator", backend.revision)
                const base = a === "gpu" ? "Sempre a placa de vídeo."
                           : a === "cpu" ? "Sempre o processador."
                           : "Automático: a placa de vídeo dedicada, senão o processador."
                return base + " Se a placa de vídeo falhar, o surr repete no processador e avisa."
            }
            below: Segmented {
                options: [
                    { value: "auto", label: "Automático" },
                    { value: "gpu", label: "Placa de vídeo" },
                    { value: "cpu", label: "Processador" }
                ]
                value: backend.v("Local/accelerator", backend.revision)
                onActivated: (value) => backend.setV("Local/accelerator", value)
            }
        }
        SettingRow {
            visible: models.devices.length > 1
            title: "Placa de vídeo"
            below: Select {
                textRole: "name"
                valueRole: "uuid"
                model: [{ uuid: "", name: "A de mais memória (padrão)" }].concat(models.devices)
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(backend.v("Local/gpuDevice", 0)))
                onActivated: backend.setV("Local/gpuDevice", currentValue)
                Accessible.name: "Placa de vídeo"
            }
        }
        SettingRow {
            title: "Descarregar da memória"
            description: "Minutos parado até liberar a memória; 0 = logo após cada ditado."
            Stepper {
                from: 0
                to: 240
                value: backend.v("Local/unloadMinutes", backend.revision)
                unit: "min"
                accessibleName: "Descarregar da memória depois de (minutos)"
                onValueModified: backend.setV("Local/unloadMinutes", value)
            }
        }
        ActionRow {
            iconName: "media-playback-start-symbolic"
            text: models.testing ? "Testando…" : "Testar com o clipe de exemplo"
            busy: models.testing
            enabled: !models.testing && modelCombo.currentIndex >= 0
            description: models.testResult !== "" ? models.testResult
                       : "Carrega o modelo escolhido, com o acelerador escolhido, e transcreve 7 s de português."
            onClicked: models.test()
        }
    }

    SectionTitle { title: "Catálogo" }
    Repeater {
        model: models.entries
        delegate: Card {
            id: entry
            required property var modelData
            required property int index
            readonly property string modelState: modelData.state
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            highlighted: modelState === "downloading"
            padding: Kirigami.Units.gridUnit

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.largeSpacing
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.1)
                        implicitHeight: implicitWidth
                        radius: Brand.radiusControl
                        gradient: Gradient {
                            GradientStop { position: 0; color: entry.modelState === "ready" ? Brand.hue(1)[0] : page.dark ? "#3a3852" : "#e4e1ef" }
                            GradientStop { position: 1; color: entry.modelState === "ready" ? Brand.hue(1)[1] : page.dark ? "#2a2840" : "#d2cee3" }
                        }
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                            source: "drive-harddisk-symbolic"
                            color: entry.modelState === "ready" ? "#ffffff" : Brand.text2(page.dark)
                            isMask: true
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        Flow {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing
                            QQC2.Label {
                                text: entry.modelData.name
                                color: Brand.text(page.dark)
                                font.bold: true
                                textFormat: Text.PlainText
                            }
                            Chip {
                                visible: entry.modelData.isDefault === true
                                text: "recomendado"
                                tone: "accent"
                                iconName: "starred-symbolic"
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: entry.modelData.description
                            color: Brand.text2(page.dark)
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                        }
                    }
                    Chip {
                        Layout.alignment: Qt.AlignTop
                        text: {
                            switch (entry.modelState) {
                            case "ready": return "Baixado"
                            case "downloading": return "Baixando " + Math.round(entry.modelData.progress * 100) + "%"
                            case "verifying": return "Conferindo…"
                            case "corrupt": return "Arquivo corrompido"
                            default: return entry.modelData.size
                            }
                        }
                        tone: entry.modelState === "corrupt" ? "danger"
                            : entry.modelState === "ready" ? "success"
                            : entry.modelState === "downloading" || entry.modelState === "verifying" ? "accent"
                            : "neutral"
                        dot: entry.modelState === "downloading" || entry.modelState === "verifying"
                        pulse: dot
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: !entry.modelData.custom
                    spacing: Kirigami.Units.smallSpacing
                    Chip { text: entry.modelData.size || ""; visible: text !== "" }
                    Chip { text: entry.modelData.languages || ""; visible: text !== ""; iconName: "globe-symbolic" }
                    Chip { visible: entry.modelData.recommendedCpu === true; text: "bom também no processador"; tone: "success" }
                }
                HelpText {
                    visible: !entry.modelData.custom && !!entry.modelData.wer
                    text: "Taxa de erro: " + (entry.modelData.wer || "")
                }
                HelpText {
                    visible: !entry.modelData.custom && entry.modelData.license !== undefined
                    text: "Licença " + entry.modelData.license + (entry.modelData.attribution ? " · " + entry.modelData.attribution : "")
                    opacity: 0.85
                }
                ProgressLine {
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: entry.modelState === "downloading"
                    value: entry.modelData.progress
                }
                RowLayout {
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing
                    visible: baixar.visible || cancelar.visible || apagar.visible
                    ActionButton {
                        id: baixar
                        visible: !entry.modelData.custom && (entry.modelState === "absent" || entry.modelState === "corrupt")
                        text: "Baixar"
                        icon.name: "download-symbolic"
                        tone: "primary"
                        onClicked: models.download(entry.modelData.id)
                    }
                    ActionButton {
                        id: cancelar
                        visible: entry.modelState === "downloading"
                        text: "Cancelar"
                        icon.name: "dialog-cancel-symbolic"
                        tone: "secondary"
                        onClicked: models.cancelDownload(entry.modelData.id)
                    }
                    ActionButton {
                        id: apagar
                        visible: entry.modelState === "ready" || entry.modelState === "corrupt"
                        text: "Apagar"
                        icon.name: "edit-delete-symbolic"
                        tone: "dangerQuiet"
                        onClicked: {
                            confirmDelete.modelId = entry.modelData.id
                            confirmDelete.modelName = entry.modelData.name
                            confirmDelete.open()
                        }
                    }
                }
            }
        }
    }

    HelpText {
        Layout.topMargin: Kirigami.Units.smallSpacing
        Layout.leftMargin: Kirigami.Units.smallSpacing
        text: models.benchNote
        visible: text !== ""
    }

    ConfirmDialog {
        id: confirmDelete
        property string modelId
        property string modelName
        title: "Apagar o modelo?"
        message: "\"" + modelName + "\" sai do disco. Para usar de novo, será preciso baixar outra vez."
        confirmText: "Apagar"
        onAccepted: models.remove(modelId)
    }
}
