#include "WindowShadow.h"

#include <QRectF>

#include <algorithm>
#include <cmath>

namespace surr {

namespace {

/// A opacidade de uma camada a `d` px da borda da sombra (negativo por
/// dentro): cheia por dentro, caindo até zero em `size` px. A curva t^2,4 é a
/// da sombra de antes, que imita um desfoque.
double layerAlpha(const ShadowLayer &layer, double alpha, double d)
{
    if (d <= 0) {
        return alpha;
    }
    const double t = std::clamp(1.0 - d / layer.size, 0.0, 1.0);
    return alpha * std::pow(t, 2.4);
}

/// Distância de (x, y) até o retângulo `rect` de cantos de raio `r`
/// (negativa por dentro).
double distanceTo(const QRectF &rect, int r, double x, double y)
{
    const QPointF center = rect.center();
    const double qx = std::abs(x - center.x()) - (rect.width() / 2 - r);
    const double qy = std::abs(y - center.y()) - (rect.height() / 2 - r);
    const double outside = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0));
    return outside + std::min(std::max(qx, qy), 0.0) - r;
}

} // namespace

QMargins windowShadowPadding()
{
    int side = 0;
    int top = 0;
    int bottom = 0;
    for (const ShadowLayer &layer : {kWindowContact, kWindowAmbient}) {
        side = std::max(side, layer.size);
        top = std::max(top, layer.size - layer.y);
        bottom = std::max(bottom, layer.size + layer.y);
    }
    return QMargins(side, top, side, bottom);
}

QImage windowShadowImage(QSize window, int radius, qreal dpr, bool dark)
{
    const QMargins pad = windowShadowPadding();
    const int w = pad.left() + window.width() + pad.right();
    const int h = pad.top() + window.height() + pad.bottom();
    const QRgb tint = dark ? kShadowTintDark : kShadowTintLight;

    QImage image(qRound(w * dpr), qRound(h * dpr), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    // Cada camada é a janela deslocada para baixo: luz de cima, mais sombra
    // embaixo.
    const QRectF frame(pad.left(), pad.top(), window.width(), window.height());
    const QRectF contact = frame.translated(0, kWindowContact.y);
    const QRectF ambient = frame.translated(0, kWindowAmbient.y);
    const double contactAlpha = dark ? kWindowContact.alphaDark : kWindowContact.alphaLight;
    const double ambientAlpha = dark ? kWindowAmbient.alphaDark : kWindowAmbient.alphaLight;
    for (int py = 0; py < image.height(); ++py) {
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(py));
        for (int px = 0; px < image.width(); ++px) {
            const double x = (px + 0.5) / dpr;
            const double y = (py + 0.5) / dpr;
            const double a1 = layerAlpha(kWindowContact, contactAlpha, distanceTo(contact, radius, x, y));
            const double a2 = layerAlpha(kWindowAmbient, ambientAlpha, distanceTo(ambient, radius, x, y));
            // A de contato por cima da ambiente.
            double a = a1 + a2 * (1.0 - a1);
            // Fora o que a janela cobre, com a borda suave do arco: a fração
            // do pixel físico que fica dentro da forma da janela.
            const double covered = std::clamp(0.5 - distanceTo(frame, radius, x, y) * dpr, 0.0, 1.0);
            a *= 1.0 - covered;
            line[px] = qPremultiply(qRgba(qRed(tint), qGreen(tint), qBlue(tint), qRound(255 * a)));
        }
    }
    image.setDevicePixelRatio(dpr);
    return image;
}

WindowShadowTiles windowShadowTiles(int radius, qreal dpr, bool dark)
{
    const QMargins pad = windowShadowPadding();
    const int drop = std::max(kWindowContact.y, kWindowAmbient.y);
    // Largura: só os dois cantos e a coluna do meio. Altura: a coluna do meio
    // desce `drop` px, para a linha que vira lateral passar do arco de cima
    // da camada mais deslocada; embaixo sobram `radius` px de janela, o canto.
    const QSize window(2 * radius + 1, 2 * radius + 1 + drop);
    const QImage image = windowShadowImage(window, radius, dpr, dark);
    const int w = pad.left() + window.width() + pad.right();
    const int h = pad.top() + window.height() + pad.bottom();
    const int cx = pad.left() + radius;      // coluna do meio
    const int cy = pad.top() + drop + radius; // linha do meio

    auto cut = [&](int x, int y, int tw, int th) {
        QImage part = image.copy(qRound(x * dpr), qRound(y * dpr), qRound(tw * dpr), qRound(th * dpr));
        part.setDevicePixelRatio(dpr);
        return part;
    };
    WindowShadowTiles tiles;
    tiles.topLeft = cut(0, 0, cx, cy);
    tiles.top = cut(cx, 0, 1, pad.top());
    tiles.topRight = cut(cx + 1, 0, w - cx - 1, cy);
    tiles.right = cut(pad.left() + window.width(), cy, pad.right(), 1);
    tiles.bottomRight = cut(cx + 1, cy + 1, w - cx - 1, h - cy - 1);
    tiles.bottom = cut(cx, pad.top() + window.height(), 1, pad.bottom());
    tiles.bottomLeft = cut(0, cy + 1, cx, h - cy - 1);
    tiles.left = cut(0, cy, pad.left(), 1);
    return tiles;
}

} // namespace surr
