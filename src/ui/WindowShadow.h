#pragma once

#include <QImage>
#include <QMargins>
#include <QSize>

namespace surr {

/**
 * A sombra da janela de Configurações, desenhada pelo KWin com os ladrilhos
 * que o surr entrega (KWindowShadow): o degrau "window" da escala de
 * elevação do Brand.js (`elevations.window`), em duas camadas tingidas, com
 * uma luz só, de cima.
 *
 * - contato: curta, colada, mais escura; diz onde a janela encosta;
 * - ambiente: larga e suave; diz a altura.
 *
 * Os números e as cores são os do Brand.js, e o WindowShadowTest lê o
 * Brand.js para os dois lados não se separarem. Antes da 0.7, a sombra era
 * uma camada só, em preto puro (alfa 0,34), com números próprios.
 */
struct ShadowLayer {
    int y;             ///< deslocamento para baixo (a luz vem de cima)
    int size;          ///< até onde a camada passa da borda da janela
    double alphaLight; ///< opacidade no tema claro
    double alphaDark;  ///< opacidade no tema escuro
};

inline constexpr ShadowLayer kWindowContact{2, 8, 0.16, 0.50};
inline constexpr ShadowLayer kWindowAmbient{10, 56, 0.25, 0.34};
/// A cor da sombra no claro: a do texto, violeta quase preto (nunca cinza).
inline constexpr QRgb kShadowTintLight = 0xff2a2060;
/// No escuro: quase preto, com o mesmo violeta.
inline constexpr QRgb kShadowTintDark = 0xff05040c;

/// Quanto a sombra passa da janela de cada lado: a camada ambiente manda.
QMargins windowShadowPadding();

/**
 * A sombra inteira em volta de uma janela de `window` pixels lógicos, com os
 * cantos de raio `radius`, em pixels físicos (`dpr`). A imagem tem a janela
 * mais a folga de windowShadowPadding().
 *
 * Por dentro da forma da janela a sombra é zero: a barra lateral é
 * translúcida (desfoque do KWin), e a sombra que continuasse por baixo dela
 * apareceria através dela. Era o quadrado escuro de 12 px nos dois cantos
 * da esquerda, visto na captura do KWin aninhado em 2026-12-02.
 */
QImage windowShadowImage(QSize window, int radius, qreal dpr, bool dark);

/**
 * Os oito ladrilhos que o KWin espera, recortados da sombra de uma janela
 * mínima. Os cantos entram por baixo da janela (é o que aparece atrás dos
 * cantos arredondados, que são transparentes); os do meio têm 1 px lógico e
 * o KWin os estica.
 *
 * A janela mínima tem altura para que a linha que vira lateral passe do arco
 * de cima de toda camada, mesmo deslocada para baixo: tirada de dentro do
 * arco, a lateral sairia mais clara que o certo, e a sombra engrossaria de
 * repente perto do canto de baixo.
 */
struct WindowShadowTiles {
    QImage topLeft;
    QImage top;
    QImage topRight;
    QImage right;
    QImage bottomRight;
    QImage bottom;
    QImage bottomLeft;
    QImage left;
};
WindowShadowTiles windowShadowTiles(int radius, qreal dpr, bool dark);

} // namespace surr
