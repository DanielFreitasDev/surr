#pragma once

#include <QImage>
#include <QMargins>
#include <QSize>

namespace surr {

/**
 * The Settings window's shadow, drawn by KWin with the tiles that surr hands
 * over (KWindowShadow): the "window" step of Brand.js's elevation scale
 * (`elevations.window`), in two tinted layers, with a single light, from above.
 *
 * - contact: short, tight, darker; says where the window touches;
 * - ambient: wide and soft; says the height.
 *
 * The numbers and colors are Brand.js's, and WindowShadowTest reads Brand.js
 * so the two sides do not drift apart. Before 0.7, the shadow was a single
 * layer, in pure black (alpha 0.34), with its own numbers.
 */
struct ShadowLayer {
    int y;             ///< downward offset (the light comes from above)
    int size;          ///< how far the layer extends past the window edge
    double alphaLight; ///< opacity in the light theme
    double alphaDark;  ///< opacity in the dark theme
};

inline constexpr ShadowLayer kWindowContact{2, 8, 0.16, 0.50};
inline constexpr ShadowLayer kWindowAmbient{10, 56, 0.25, 0.34};
/// The shadow color in the light theme: the text's, near-black violet (never gray).
inline constexpr QRgb kShadowTintLight = 0xff2a2060;
/// In the dark theme: near-black, with the same violet.
inline constexpr QRgb kShadowTintDark = 0xff05040c;

/// How far the shadow extends past the window on each side: the ambient layer decides.
QMargins windowShadowPadding();

/**
 * The whole shadow around a window of `window` logical pixels, with corners
 * of radius `radius`, in physical pixels (`dpr`). The image is the window plus
 * the margin of windowShadowPadding().
 *
 * Inside the window's shape the shadow is zero: the sidebar is translucent
 * (KWin blur), and a shadow that continued underneath it would show through.
 * It was the dark 12 px square at the two left corners, seen in the nested
 * KWin capture on 2026-12-02.
 */
QImage windowShadowImage(QSize window, int radius, qreal dpr, bool dark);

/**
 * The eight tiles KWin expects, cut from the shadow of a minimal window. The
 * corners go under the window (that is what shows behind the rounded corners,
 * which are transparent); the middle ones are 1 logical px and KWin stretches
 * them.
 *
 * The minimal window is tall enough that the line that becomes the side goes
 * past the top arc of every layer, even when shifted downward: taken from
 * inside the arc, the side would come out lighter than it should, and the
 * shadow would suddenly thicken near the bottom corner.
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
