import QtQuick
import "capsules"

/*
 * A janela da cápsula, criada pelo OverlayController no daemon. Discreta, sem
 * foco, coerente com o Plasma.
 *
 * O desenho todo mora em capsules/: o CapsuleView traduz o estado e carrega o
 * estilo escolhido. O C++ escreve direto nas propriedades dele (state, level,
 * seconds, message e a aparência), porque esta é a raiz da janela.
 */
CapsuleView {
}
