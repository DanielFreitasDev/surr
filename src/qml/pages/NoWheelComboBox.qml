import QtQuick
import org.kde.kirigamiaddons.formcard as FormCard

// Roda do mouse trocando o valor sem querer é um clássico de formulário que
// rola: o combo ignora a roda (o mesmo cuidado da janela da 0.1.0).
FormCard.FormComboBoxDelegate {
    WheelHandler { onWheel: (e) => e.accepted = true }
}
