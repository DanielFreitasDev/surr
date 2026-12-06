// The capsule appearance (Capsule group of surrrc) reaches its window:
//  - the window grows with the chosen size, and the margin subtracts the
//    slack it has for glow and shadow: the capsule always stays at the same
//    distance from the screen edge, the one from before 0.4;
//  - "top" anchors the window to the other edge;
//  - style and color apply at once, but size and position wait for the capsule
//    to disappear (recreating the surface in the middle of a dictation would
//    make it flicker);
//  - an unknown style becomes Classic, and "system" uses the accent color;
//  - the capsule theme reaches QML, and automatic re-reads the system theme on
//    each recording (switching the Plasma theme does not require restarting
//    the daemon).
// No session bus: the capsule does not ask KWin anything here.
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

/// From the capsule to the bottom edge of the screen: the old window sat 66 px
/// from the edge, and the capsule 8 px inside it.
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
        const QByteArray noBus = QByteArray("unix:path=") + QFile::encodeName(m_dir.filePath(QStringLiteral("no-dbus")));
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
        QCOMPARE(root->property("styleId").toString(), QStringLiteral("classic"));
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

        // Capsule on screen, as in the middle of a dictation.
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view));
        CapsuleAppearance big = look(QStringLiteral("large"));
        big.style = QStringLiteral("aurora");
        overlay.setAppearance(big);

        // The style already changed; the size did not.
        QCOMPARE(root->property("styleId").toString(), QStringLiteral("aurora"));
        QCOMPARE(root->property("sizeId").toString(), QStringLiteral("medium"));
        QCOMPARE(view->size(), before);

        // A second change, color only, with the capsule still on screen: the
        // size keeps waiting (before, this call applied it).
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

        // Plasma accent color: the one in the application palette.
        a.color = QStringLiteral("system");
        overlay.setAppearance(a);
        QCOMPARE(root->property("accent").value<QColor>(), QGuiApplication::palette().color(QPalette::Highlight));

        // A style that does not exist (hand-edited surrrc): Classic, in its color.
        a.style = QStringLiteral("does-not-exist");
        a.color = QStringLiteral("invalid-color");
        overlay.setAppearance(a);
        const QJSValue info = root->property("styleInfo").value<QJSValue>();
        QCOMPARE(info.property(QStringLiteral("id")).toString(), QStringLiteral("classic"));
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

        // Plasma switched to light with the daemon running: it applies on the
        // next recording, without restarting anything.
        QGuiApplication::setPalette(lightPalette);
        overlay.beginRecording();
        QVERIFY(!root->property("systemDark").toBool());
        QVERIFY(!root->property("dark").toBool());
        auto *styleItem = root->property("styleItem").value<QQuickItem *>();
        QVERIFY(styleItem);
        QVERIFY(!styleItem->property("dark").toBool());
        overlay.dismiss();

        // Pinned, the capsule ignores the system theme.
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
