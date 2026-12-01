import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

SurrPage {
    id: page
    title: "Áudio"
    subtitle: "O microfone e os sons de aviso."

    SectionTitle { title: "Entrada" }
    Card {
        SettingRow {
            iconName: "audio-input-microphone-symbolic"
            tint: page.hue[1]
            title: "Microfone"
            description: "O que o surr escuta enquanto você segura o atalho."
            below: Select {
                model: ["Padrão do sistema"].concat(backend.inputDevices)
                Component.onCompleted: {
                    var i = backend.inputDeviceIds.indexOf(backend.inputDeviceId)
                    currentIndex = i < 0 ? 0 : i + 1
                }
                onActivated: backend.inputDeviceId =
                    currentIndex === 0 ? "" : backend.inputDeviceIds[currentIndex - 1]
                Accessible.name: "Microfone"
            }
        }
    }

    SectionTitle { title: "Sons" }
    Card {
        SwitchRow {
            id: sounds
            iconName: "audio-volume-high-symbolic"
            tint: page.hue[1]
            text: "Tocar sons de início, fim e erro"
            description: "Gerados pelo próprio surr. Enquanto o som de início toca, o que o microfone capta é silenciado, para ele não entrar na gravação."
            checked: backend.v("Feedback/soundsEnabled", backend.revision)
            onToggled: backend.setV("Feedback/soundsEnabled", checked)
        }
        SettingRow {
            enabled: sounds.checked
            title: "Volume"
            below: RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing
                Kirigami.Icon {
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    source: "audio-volume-low-symbolic"
                    color: Brand.text2(page.dark)
                    isMask: true
                }
                SliderControl {
                    from: 0
                    to: 1
                    stepSize: 0.05
                    value: backend.v("Feedback/volume", backend.revision)
                    onMoved: backend.setV("Feedback/volume", value)
                    Accessible.name: "Volume dos sons"
                }
                Chip {
                    Layout.minimumWidth: Kirigami.Units.gridUnit * 3
                    text: Math.round(backend.v("Feedback/volume", backend.revision) * 100) + "%"
                    tone: "accent"
                }
            }
        }
        SettingRow {
            enabled: sounds.checked
            title: "Saída dos sons"
            below: Select {
                model: ["Padrão do sistema"].concat(backend.outputDevices)
                Component.onCompleted: {
                    var i = backend.outputDeviceIds.indexOf(backend.v("Feedback/outputDevice", 0))
                    currentIndex = i < 0 ? 0 : i + 1
                }
                onActivated: backend.setV("Feedback/outputDevice",
                    currentIndex === 0 ? "" : backend.outputDeviceIds[currentIndex - 1])
                Accessible.name: "Saída dos sons"
            }
        }
    }
}
