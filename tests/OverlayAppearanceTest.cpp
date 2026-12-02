// A aparência da cápsula (grupo Capsule do surrrc) chega à janela dela:
//  - a janela cresce com o tamanho escolhido, e a margem desconta a folga
//    que ela tem para brilho e sombra: a cápsula fica sempre à mesma
//    distância da borda da tela, a de antes da 0.4;
//  - "em cima" ancora a janela na outra borda;
//  - estilo e cor valem na hora, mas tamanho e posição esperam a cápsula
//    sumir (recriar a superfície no meio do ditado a faria piscar);
//  - estilo desconhecido vira a Clássica, e "system" usa a cor de destaque;
//  - o tema da cápsula chega ao QML, e o automático relê o tema do sistema
//    a cada gravação (trocar o tema do Plasma não pede reiniciar o daemon).
// Sem barramento de sessão: a cápsula não pergunta nada ao KWin aqui.
#include "OverlayController.h"

#include <QFile>
#include <QGuiApplication>
#include <QJSValue>
#include <QPalette>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTest>

#if __has_include(<LayerShellQt/Window>)
#include <LayerShellQt/Window>
#define SURR_HAS_LAYERSHELL 1
#endif

using namespace surr;

namespace {

/// Da cápsula até a borda de baixo da tela: a janela antiga ficava a 66 px
/// da borda, e a cápsula, 8 px dentro dela.
constexpr int kBottomGap = 74;
constexpr int kTopGap = 48;

QQuickView *capsuleView()
{
    for (QWindow *w : QGuiApplication::allWindows()) {
        if (auto *view = qobject_cast<QQuickView *>(w)) {
            return view;
        }
    }
    return nullptr;
}

CapsuleAppearance look(const QString &size, const QString &position = QStringLiteral("bottom"))
{
    CapsuleAppearance a;
    a.size = size;
    a.position = position;
    return a;
}

} // namespace

class OverlayAppearanceTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        const QByteArray noBus = QByteArray("unix:path=") + QFile::encodeName(m_dir.filePath(QStringLiteral("sem-dbus")));
        qputenv("DBUS_SESSION_BUS_ADDRESS", noBus);
    }

    void defaultIsTheOldCapsule()
    {
        OverlayController overlay;
        QVERIFY(overlay.initialize());
        QQuickView *view = capsuleView();
        QVERIFY(view);
        QObject *root = view->rootObject();
        QVERIFY(root);
        QCOMPARE(root->property("styleId").toString(), QStringLiteral("classica"));
        QCOMPARE(root->property("sizeId").toString(), QStringLiteral("medium"));
        QCOMPARE(view->size(), QSize(root->property("canvasWidth").toInt(), root->property("canvasHeight").toInt()));
#ifdef SURR_HAS_LAYERSHELL
        auto *layer = LayerShellQt::Window::get(view);
        QVERIFY(layer);
        QCOMPARE(layer->anchors(), LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorBottom));
        QCOMPARE(layer->margins().bottom() + root->property("edgeInset").toInt(), kBottomGap);
        QCOMPARE(layer->desiredSize(), view->size());
#endif
    }

    void sizeGrowsTheWindowNotTheGap()
    {
        OverlayController overlay;
        QVERIFY(overlay.initialize());
        QQuickView *view = capsuleView();
        QVERIFY(view);
        QObject *root = view->rootObject();
        int previousWidth = 0;
        for (const QString &size : {QStringLiteral("small"), QStringLiteral("medium"), QStringLiteral("large")}) {
            overlay.setAppearance(look(size));
            QCOMPARE(root->property("sizeId").toString(), size);
            const QSize canvas(root->property("canvasWidth").toInt(), root->property("canvasHeight").toInt());
            QCOMPARE(view->size(), canvas);
            QVERIFY2(canvas.width() > previousWidth, qPrintable(size));
            previousWidth = canvas.width();
#ifdef SURR_HAS_LAYERSHELL
            auto *layer = LayerShellQt::Window::get(view);
            QCOMPARE(layer->margins().bottom() + root->property("edgeInset").toInt(), kBottomGap);
            QCOMPARE(layer->desiredSize(), canvas);
#endif
        }
    }

    void topAnchorsTheOtherEdge()
    {
        OverlayController overlay;
        QVERIFY(overlay.initialize());
        overlay.setAppearance(look(QStringLiteral("large"), QStringLiteral("top")));
        QQuickView *view = capsuleView();
        QVERIFY(view);
        QObject *root = view->rootObject();
        QCOMPARE(root->property("placement").toString(), QStringLiteral("top"));
        QVERIFY(root->property("atTop").toBool());
#ifdef SURR_HAS_LAYERSHELL
        auto *layer = LayerShellQt::Window::get(view);
        QCOMPARE(layer->anchors(), LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop));
        QCOMPARE(layer->margins().top() + root->property("edgeInset").toInt(), kTopGap);
        QCOMPARE(layer->margins().bottom(), 0);
#endif
    }

    void geometryWaitsForTheCapsuleToHide()
    {
        OverlayController overlay;
        QVERIFY(overlay.initialize());
        QQuickView *view = capsuleView();
        QVERIFY(view);
        QObject *root = view->rootObject();
        const QSize before = view->size();

        // Cápsula na tela, como no meio de um ditado.
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view));
        CapsuleAppearance big = look(QStringLiteral("large"));
        big.style = QStringLiteral("aurora");
        overlay.setAppearance(big);

        // O estilo já trocou; o tamanho, não.
        QCOMPARE(root->property("styleId").toString(), QStringLiteral("aurora"));
        QCOMPARE(root->property("sizeId").toString(), QStringLiteral("medium"));
        QCOMPARE(view->size(), before);

        // Uma segunda mudança, só de cor, ainda com a cápsula na tela: o
        // tamanho continua esperando (antes, esta chamada o aplicava).
        big.color = QStringLiteral("#1fd1c1");
        overlay.setAppearance(big);
        QCOMPARE(root->property("accent").value<QColor>(), QColor(QStringLiteral("#1fd1c1")));
        QCOMPARE(root->property("sizeId").toString(), QStringLiteral("medium"));
        QCOMPARE(view->size(), before);
        QVERIFY(view->isVisible());

        overlay.dismiss();
        QCOMPARE(root->property("sizeId").toString(), QStringLiteral("large"));
        QVERIFY(view->size().width() > before.width());
        QCOMPARE(view->size(), QSize(root->property("canvasWidth").toInt(), root->property("canvasHeight").toInt()));
    }

    void styleAndColorReachTheQml()
    {
        OverlayController overlay;
        QVERIFY(overlay.initialize());
        QObject *root = capsuleView()->rootObject();

        CapsuleAppearance a;
        a.style = QStringLiteral("neon");
        a.color = QStringLiteral("#1fd1c1");
        overlay.setAppearance(a);
        QCOMPARE(root->property("accent").value<QColor>(), QColor(QStringLiteral("#1fd1c1")));
        auto *styleItem = root->property("styleItem").value<QQuickItem *>();
        QVERIFY(styleItem);
        QVERIFY(QString::fromLatin1(styleItem->metaObject()->className()).startsWith(QLatin1String("CapsuleNeon")));

        // Cor de destaque do Plasma: a da paleta do aplicativo.
        a.color = QStringLiteral("system");
        overlay.setAppearance(a);
        QCOMPARE(root->property("accent").value<QColor>(), QGuiApplication::palette().color(QPalette::Highlight));

        // Estilo que não existe (surrrc editado à mão): a Clássica, na cor dela.
        a.style = QStringLiteral("nao-existe");
        a.color = QStringLiteral("cor-invalida");
        overlay.setAppearance(a);
        const QJSValue info = root->property("styleInfo").value<QJSValue>();
        QCOMPARE(info.property(QStringLiteral("id")).toString(), QStringLiteral("classica"));
        QCOMPARE(root->property("accent").value<QColor>(), QColor(QStringLiteral("#e05252")));
    }

    void themeFollowsTheSystemOnEachRecording()
    {
        const QPalette original = QGuiApplication::palette();
        QPalette darkPalette = original;
        darkPalette.setColor(QPalette::Window, QColor(QStringLiteral("#202124")));
        QPalette lightPalette = original;
        lightPalette.setColor(QPalette::Window, QColor(QStringLiteral("#eff0f1")));

        QGuiApplication::setPalette(darkPalette);
        OverlayController overlay;
        QVERIFY(overlay.initialize());
        QObject *root = capsuleView()->rootObject();
        QCOMPARE(root->property("themeChoice").toString(), QStringLiteral("auto"));
        QVERIFY(root->property("dark").toBool());

        // O Plasma passou para o claro com o daemon de pé: vale na próxima
        // gravação, sem reiniciar nada.
        QGuiApplication::setPalette(lightPalette);
        overlay.beginRecording();
        QVERIFY(!root->property("systemDark").toBool());
        QVERIFY(!root->property("dark").toBool());
        auto *styleItem = root->property("styleItem").value<QQuickItem *>();
        QVERIFY(styleItem);
        QVERIFY(!styleItem->property("dark").toBool());
        overlay.dismiss();

        // Fixada, a cápsula ignora o tema do sistema.
        CapsuleAppearance a;
        a.theme = QStringLiteral("dark");
        overlay.setAppearance(a);
        QCOMPARE(root->property("themeChoice").toString(), QStringLiteral("dark"));
        QVERIFY(root->property("dark").toBool());
        a.theme = QStringLiteral("light");
        QGuiApplication::setPalette(darkPalette);
        overlay.setAppearance(a);
        overlay.beginRecording();
        QVERIFY(!root->property("dark").toBool());
        overlay.dismiss();
        QGuiApplication::setPalette(original);
    }
};

QTEST_MAIN(OverlayAppearanceTest)
#include "OverlayAppearanceTest.moc"
