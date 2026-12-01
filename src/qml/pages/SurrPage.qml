import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

/*
 * Base de toda página: título, uma frase dizendo para que ela serve e o
 * conteúdo rolando por baixo. O filho de um ScrollView se amarra a
 * availableWidth, nunca à largura da janela (ver
 * gotcha-scrollview-availablewidth.md): a barra de rolagem desconta dali.
 */
QQC2.ScrollView {
    id: page
    property string title: ""
    property string subtitle: ""
    default property alias content: column.data

    contentWidth: availableWidth
    clip: true
    // Tamanho natural fixo: quem dá a largura é o Loader (fillWidth). Deixar o
    // implícito seguir o conteúdo, que segue availableWidth, fecha um laço de
    // ligação no ScrollView do org.kde.desktop (medido nos instantâneos).
    implicitWidth: Kirigami.Units.gridUnit * 24
    implicitHeight: Kirigami.Units.gridUnit * 20
    // O cartão do FormCard (ShadowedRectangle) não respeita o recorte da área
    // rolável e, rolado para fora, pintava por cima do rodapé (medido nos
    // instantâneos de 760×520, nos renderizadores RHI e software). Uma camada
    // própria corta tudo na borda da página.
    layer.enabled: true

    ColumnLayout {
        id: column
        width: page.availableWidth
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 30
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Kirigami.Units.gridUnit
            Layout.leftMargin: Kirigami.Units.largeSpacing
            Layout.rightMargin: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing
            Kirigami.Heading {
                level: 1
                text: page.title
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            QQC2.Label {
                text: page.subtitle
                visible: text !== ""
                opacity: 0.75
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
        }
    }
}
