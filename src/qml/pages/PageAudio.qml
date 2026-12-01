import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

SurrPage {
    title: "Áudio"
    subtitle: "O microfone e os sons de aviso."

    FormCard.FormHeader { title: "Microfone" }
    FormCard.FormCard {
        NoWheelComboBox {
            text: "Microfone"
            model: ["Padrão do sistema"].concat(backend.inputDevices)
            Component.onCompleted: {
                var i = backend.inputDeviceIds.indexOf(backend.inputDeviceId)
                currentIndex = i < 0 ? 0 : i + 1
            }
            onActivated: backend.inputDeviceId =
                currentIndex === 0 ? "" : backend.inputDeviceIds[currentIndex - 1]
        }
    }

    FormCard.FormHeader { title: "Sons" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            id: sounds
            text: "Tocar sons de início, fim e erro"
            description: "Gerados pelo próprio surr. Enquanto o som de início toca, o que o microfone capta é silenciado, para ele não entrar na gravação."
            checked: backend.v("Feedback/soundsEnabled", backend.revision)
            onToggled: backend.setV("Feedback/soundsEnabled", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.AbstractFormDelegate {
            enabled: sounds.checked
            background: null
            contentItem: RowLayout {
                QQC2.Label { text: "Volume" }
                QQC2.Slider {
                    Layout.fillWidth: true
                    from: 0; to: 1; stepSize: 0.05
                    value: backend.v("Feedback/volume", backend.revision)
                    onMoved: backend.setV("Feedback/volume", value)
                    Accessible.name: "Volume dos sons"
                }
                QQC2.Label { text: Math.round(backend.v("Feedback/volume", backend.revision) * 100) + "%" }
            }
        }
        FormCard.FormDelegateSeparator {}
        NoWheelComboBox {
            enabled: sounds.checked
            text: "Saída dos sons"
            model: ["Padrão do sistema"].concat(backend.outputDevices)
            Component.onCompleted: {
                var i = backend.outputDeviceIds.indexOf(backend.v("Feedback/outputDevice", 0))
                currentIndex = i < 0 ? 0 : i + 1
            }
            onActivated: backend.setV("Feedback/outputDevice",
                currentIndex === 0 ? "" : backend.outputDeviceIds[currentIndex - 1])
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
