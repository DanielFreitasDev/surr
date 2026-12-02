// A sombra da janela de Configurações (0.6), que o KWin desenha com os
// ladrilhos do WindowShadow:
//  - os números e as cores são os do degrau "window" do Brand.js;
//  - os oito ladrilhos, montados como o KWin monta, refazem a sombra inteira
//    de uma janela grande, sem degrau nas laterais;
//  - por baixo da janela não há sombra (a barra lateral é translúcida, e o
//    canto de baixo mostrava um quadrado escuro através dela);
//  - a luz vem de cima, e a cor é a tinta do tema, não cinza.
// Sem compositor: só imagens.
#include "WindowShadow.h"

#include <QFile>
#include <QJSEngine>
#include <QTest>

#include <cmath>

using namespace surr;

namespace {

constexpr int kRadius = 12; // o windowRadius do Settings.qml

/// O pixel (premultiplicado) da imagem, em pixels físicos.
QRgb at(const QImage &image, int x, int y)
{
    return reinterpret_cast<const QRgb *>(image.constScanLine(y))[x];
}

/// Monta os ladrilhos em volta de uma janela de `window` px lógicos como o
/// KWin: cantos no tamanho deles, encostados nos cantos da área da sombra;
/// lados esticados entre os cantos.
QImage assemble(const WindowShadowTiles &t, QSize window, qreal dpr)
{
    const QMargins pad = windowShadowPadding();
    QImage out(qRound((pad.left() + window.width() + pad.right()) * dpr),
               qRound((pad.top() + window.height() + pad.bottom()) * dpr), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    const int w = out.width();
    const int h = out.height();
    auto put = [&](const QImage &tile, int x0, int y0, int tw, int th) {
        for (int y = 0; y < th; ++y) {
            for (int x = 0; x < tw; ++x) {
                const int sx = x * tile.width() / tw;
                const int sy = y * tile.height() / th;
                reinterpret_cast<QRgb *>(out.scanLine(y0 + y))[x0 + x] = at(tile, sx, sy);
            }
        }
    };
    const QSize tl = t.topLeft.size();
    const QSize tr = t.topRight.size();
    const QSize br = t.bottomRight.size();
    const QSize bl = t.bottomLeft.size();
    put(t.topLeft, 0, 0, tl.width(), tl.height());
    put(t.topRight, w - tr.width(), 0, tr.width(), tr.height());
    put(t.bottomRight, w - br.width(), h - br.height(), br.width(), br.height());
    put(t.bottomLeft, 0, h - bl.height(), bl.width(), bl.height());
    put(t.top, tl.width(), 0, w - tl.width() - tr.width(), t.top.height());
    put(t.bottom, bl.width(), h - t.bottom.height(), w - bl.width() - br.width(), t.bottom.height());
    put(t.left, 0, tl.height(), t.left.width(), h - tl.height() - bl.height());
    put(t.right, w - t.right.width(), tr.height(), t.right.width(), h - tr.height() - br.height());
    return out;
}

int maxChannelDiff(const QImage &a, const QImage &b, QPoint *where)
{
    int worst = 0;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QRgb p = at(a, x, y);
            const QRgb q = at(b, x, y);
            const int d = std::max({std::abs(qAlpha(p) - qAlpha(q)), std::abs(qRed(p) - qRed(q)),
                                    std::abs(qGreen(p) - qGreen(q)), std::abs(qBlue(p) - qBlue(q))});
            if (d > worst) {
                worst = d;
                *where = QPoint(x, y);
            }
        }
    }
    return worst;
}

} // namespace

class WindowShadowTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void numbersAreTheBrandOnes()
    {
        QFile file(QStringLiteral(SURR_SOURCE_DIR "/src/qml/components/Brand.js"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QString code = QString::fromUtf8(file.readAll());
        // Diretiva do QML, não JavaScript.
        code.remove(QStringLiteral(".pragma library"));
        QJSEngine js;
        const QJSValue result = js.evaluate(code);
        QVERIFY2(!result.isError(), qPrintable(result.toString()));

        const QJSValue level = js.globalObject().property(QStringLiteral("elevations")).property(QStringLiteral("window"));
        QVERIFY(level.isObject());
        auto num = [&](const char *key, int i) {
            return level.property(QString::fromLatin1(key)).property(i).toNumber();
        };
        QCOMPARE(num("contact", 0), double(kWindowContact.y));
        QCOMPARE(num("contact", 1), double(kWindowContact.size));
        QCOMPARE(num("ambient", 0), double(kWindowAmbient.y));
        QCOMPARE(num("ambient", 1), double(kWindowAmbient.size));
        QCOMPARE(num("alpha", 0), kWindowContact.alphaLight);
        QCOMPARE(num("alpha", 1), kWindowAmbient.alphaLight);
        QCOMPARE(num("alphaDark", 0), kWindowContact.alphaDark);
        QCOMPARE(num("alphaDark", 1), kWindowAmbient.alphaDark);

        // A tinta: o Brand.js devolve "#aarrggbb"; o rgb tem de ser o mesmo.
        const QJSValue tint = js.globalObject().property(QStringLiteral("shadowTint"));
        auto rgbOf = [&](bool dark) {
            const QString hex = tint.call({QStringLiteral("window"), QStringLiteral("contact"), dark}).toString();
            return hex.right(6).toUInt(nullptr, 16);
        };
        QCOMPARE(rgbOf(false), kShadowTintLight & 0xffffff);
        QCOMPARE(rgbOf(true), kShadowTintDark & 0xffffff);
    }

    void tilesRebuildTheWholeShadow_data()
    {
        QTest::addColumn<qreal>("dpr");
        QTest::addColumn<bool>("dark");
        QTest::newRow("escala 1, claro") << 1.0 << false;
        QTest::newRow("escala 1, escuro") << 1.0 << true;
        QTest::newRow("escala 2, claro") << 2.0 << false;
        QTest::newRow("escala 2, escuro") << 2.0 << true;
    }

    void tilesRebuildTheWholeShadow()
    {
        // Uma janela de verdade é muito maior que a dos ladrilhos: o KWin
        // estica os do meio. Se a linha que vira lateral saísse do arco de
        // cima, a lateral ficaria mais clara que o certo e engrossaria de
        // repente perto do canto de baixo.
        QFETCH(qreal, dpr);
        QFETCH(bool, dark);
        const QSize window(300, 200);
        const QImage tiled = assemble(windowShadowTiles(kRadius, dpr, dark), window, dpr);
        const QImage direct = windowShadowImage(window, kRadius, dpr, dark);
        QCOMPARE(tiled.size(), direct.size());
        QPoint where;
        const int diff = maxChannelDiff(tiled, direct, &where);
        QVERIFY2(diff <= 1, qPrintable(QStringLiteral("diferença de %1 níveis em (%2, %3)").arg(diff).arg(where.x()).arg(where.y())));
    }

    void nothingUnderTheWindow()
    {
        for (const qreal dpr : {1.0, 2.0}) {
            const QSize window(300, 200);
            const QImage image = windowShadowImage(window, kRadius, dpr, false);
            const QMargins pad = windowShadowPadding();
            const QRectF frame(pad.left(), pad.top(), window.width(), window.height());
            // Todo pixel físico inteiro dentro da forma arredondada: alfa 0.
            int checked = 0;
            for (int py = 0; py < image.height(); ++py) {
                for (int px = 0; px < image.width(); ++px) {
                    const double x = (px + 0.5) / dpr;
                    const double y = (py + 0.5) / dpr;
                    const double qx = std::abs(x - frame.center().x()) - (frame.width() / 2 - kRadius);
                    const double qy = std::abs(y - frame.center().y()) - (frame.height() / 2 - kRadius);
                    const double d = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0) - kRadius;
                    if (d * dpr <= -0.5) {
                        ++checked;
                        QVERIFY2(qAlpha(at(image, px, py)) == 0,
                                 qPrintable(QStringLiteral("sombra por baixo da janela em (%1, %2), escala %3").arg(px).arg(py).arg(dpr)));
                    }
                }
            }
            QVERIFY(checked > 0);
        }
    }

    void lightFromAboveInTheThemeTint()
    {
        const QSize window(300, 200);
        const QMargins pad = windowShadowPadding();
        for (const bool dark : {false, true}) {
            const QImage image = windowShadowImage(window, kRadius, 1.0, dark);
            const int middle = pad.left() + window.width() / 2;
            const int below = qAlpha(at(image, middle, pad.top() + window.height() + 10));
            const int above = qAlpha(at(image, middle, pad.top() - 1 - 10));
            QVERIFY2(below > above, qPrintable(QStringLiteral("embaixo %1, em cima %2").arg(below).arg(above)));
            // Esquerda e direita iguais: a luz não vem de lado.
            const int row = pad.top() + window.height() / 2;
            QCOMPARE(qAlpha(at(image, pad.left() - 1 - 6, row)), qAlpha(at(image, pad.left() + window.width() + 6, row)));
            // A cor, sem o alfa, é a tinta do tema (violeta quase preto), não cinza.
            const QColor color = QColor::fromRgba(qUnpremultiply(at(image, middle, pad.top() + window.height() + 2)));
            const QColor tint = QColor::fromRgb(dark ? kShadowTintDark : kShadowTintLight);
            QVERIFY(std::abs(color.red() - tint.red()) <= 2);
            QVERIFY(std::abs(color.green() - tint.green()) <= 2);
            QVERIFY(std::abs(color.blue() - tint.blue()) <= 2);
        }
    }
};

QTEST_GUILESS_MAIN(WindowShadowTest)
#include "WindowShadowTest.moc"
