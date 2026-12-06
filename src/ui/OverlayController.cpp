#include "OverlayController.h"

#include "SurrDebug.h"

#include <QCursor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPalette>
#include <QQmlContext>
#include <KLocalizedQmlContext>

#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QTimer>

#if __has_include(<LayerShellQt/Window>)
#include <LayerShellQt/Window>
#define SURR_HAS_LAYERSHELL 1
#endif

namespace surr {

namespace {
/// Distance from the capsule to the bottom edge of the screen, inherited from
/// the previous application: the window sat 66 px from the edge, and the
/// capsule 8 px inside it.
constexpr int kBottomGap = 74;
/// At the top, closer to the edge: there is rarely a panel there.
constexpr int kTopGap = 48;
/// Window size until QML reports the frame (the same as Styles.js).
constexpr QSize kFallbackCanvas(560, 144);
constexpr int kFallbackInset = 24;
constexpr int kSuccessDismissMs = 1100;
constexpr int kErrorDismissMs = 4200;

QColor systemAccent()
{
    // In the daemon (Plasma), the palette highlight is the accent color chosen
    // in the System Settings.
    return QGuiApplication::palette().color(QPalette::Highlight);
}

bool systemDark()
{
    // The same rule as the Settings window (Brand.isDark over the theme
    // background): the automatic capsule and the window never disagree.
    const QColor c = QGuiApplication::palette().color(QPalette::Window);
    return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF() < 0.5;
}
} // namespace

struct OverlayController::Private {
    QQuickView *view = nullptr;
    QTimer *dismissTimer = nullptr;
    QTimer *durationTimer = nullptr;
    QElapsedTimer clock;
    State state = State::Hidden;
    /// Screen where the surface was created. Kept by us because, under
    /// layer-shell, `QWindow::screen()` does not always reflect the real output.
    QScreen *surfaceScreen = nullptr;
    CapsuleAppearance appearance;
    /// Size or position changed with the capsule on screen: applies when it disappears.
    bool geometryPending = false;
    /// The geometry applied last (to avoid recreating the surface needlessly).
    QSize canvas;
    bool atTop = false;
    int margin = -1;
};

OverlayController::OverlayController(QObject *parent) : QObject(parent), d(new Private)
{
    // Monitor disconnected in the middle of use: forgetting the stored screen
    // forces the surface to be recreated on the next recording.
    connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen *screen) {
        if (d->surfaceScreen == screen) {
            d->surfaceScreen = nullptr;
        }
    });

    d->dismissTimer = new QTimer(this);
    d->dismissTimer->setSingleShot(true);
    connect(d->dismissTimer, &QTimer::timeout, this, &OverlayController::dismiss);

    d->durationTimer = new QTimer(this);
    d->durationTimer->setInterval(100);
    connect(d->durationTimer, &QTimer::timeout, this, [this] {
        if (d->view && d->view->rootObject()) {
            d->view->rootObject()->setProperty(
                "seconds", d->clock.isValid() ? d->clock.elapsed() / 1000.0 : 0.0);
        }
    });
}

OverlayController::~OverlayController()
{
    delete d->view;
    delete d;
}

bool OverlayController::initialize()
{
    d->view = new QQuickView;
    d->view->setResizeMode(QQuickView::SizeRootObjectToView);
    d->view->setColor(Qt::transparent);
    d->view->resize(kFallbackCanvas);

    // Neither focus nor mouse input: the capsule is purely informational.
    d->view->setFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                      | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput
                      | Qt::Tool);

    // The capsule's texts use KI18n.i18n(), which needs KDE's translation
    // context in this engine too.
    KLocalization::setupLocalizedContext(d->view->engine());
    d->view->setSource(QUrl(QStringLiteral("qrc:/qt/qml/surr/qml/Overlay.qml")));
    if (d->view->status() != QQuickView::Ready) {
        qCWarning(SURR_UI) << "could not load the capsule QML:"
                           << d->view->errors();
        return false;
    }

    pushAppearance();
    applyLayerShell();
    applyGeometry();
    return true;
}

void OverlayController::setAppearance(const CapsuleAppearance &appearance)
{
    if (appearance == d->appearance) {
        return;
    }
    const bool geometryChanged = appearance.size != d->appearance.size
        || appearance.position != d->appearance.position;
    d->appearance = appearance;
    if (!d->view) {
        return; // initialize() applies it
    }
    // Size and position recreate the surface: with the capsule on screen, it
    // would flicker in the middle of the dictation. Style and color can take
    // effect right away. A change that is already waiting keeps waiting, even
    // if the current one is only about color (found in the review: the second
    // call applied the first).
    if ((geometryChanged || d->geometryPending) && d->view->isVisible()) {
        d->geometryPending = true;
        if (auto *root = d->view->rootObject()) {
            root->setProperty("styleId", d->appearance.style);
            root->setProperty("colorChoice", d->appearance.color);
            root->setProperty("themeChoice", d->appearance.theme);
        }
        return;
    }
    pushAppearance();
    applyGeometry();
}

CapsuleAppearance OverlayController::appearance() const
{
    return d->appearance;
}

void OverlayController::pushAppearance()
{
    QObject *root = d->view ? d->view->rootObject() : nullptr;
    if (!root) {
        return;
    }
    root->setProperty("styleId", d->appearance.style);
    root->setProperty("colorChoice", d->appearance.color);
    root->setProperty("sizeId", d->appearance.size);
    root->setProperty("placement", d->appearance.position);
    root->setProperty("themeChoice", d->appearance.theme);
    root->setProperty("systemAccent", systemAccent());
    root->setProperty("systemDark", systemDark());
}

void OverlayController::applyGeometry()
{
    d->geometryPending = false;
    if (!d->view) {
        return;
    }
    // The frame comes from QML (Styles.js): the size of each option lives in
    // one place only, and the Settings preview uses the same calculation.
    QSize size = kFallbackCanvas;
    int inset = kFallbackInset;
    if (QObject *root = d->view->rootObject()) {
        const QSize fromQml(root->property("canvasWidth").toInt(), root->property("canvasHeight").toInt());
        if (!fromQml.isEmpty()) {
            size = fromQml;
            inset = root->property("edgeInset").toInt();
        }
    }
    const bool top = d->appearance.position == QLatin1String("top");
    // The window is larger than the capsule (room for glow and shadow): the
    // margin discounts that room, and the capsule is always at the same
    // distance from the edge.
    const int margin = qMax(0, (top ? kTopGap : kBottomGap) - inset);
    if (size == d->canvas && top == d->atTop && margin == d->margin) {
        return;
    }
    d->canvas = size;
    d->atTop = top;
    d->margin = margin;

#ifdef SURR_HAS_LAYERSHELL
    if (auto *layer = LayerShellQt::Window::get(d->view)) {
        // On an already created surface, a new size and anchor do not take
        // reliably: destroying it (the capsule is hidden here) forces the
        // compositor to recreate it on the next show(), as on a screen change.
        // Destroy BEFORE the resize: with the surface alive, the resize only
        // counts once the platform confirms, and destroying it before that
        // lost the new size (caught by OverlayAppearanceTest).
        d->view->destroy();
        d->surfaceScreen = nullptr;
        // Anchor to a single edge; anchoring to all four (the default) would
        // stretch the capsule across the whole screen.
        layer->setAnchors(top ? LayerShellQt::Window::AnchorTop : LayerShellQt::Window::AnchorBottom);
        layer->setMargins(top ? QMargins(0, margin, 0, 0) : QMargins(0, 0, 0, margin));
        layer->setDesiredSize(size);
    }
#endif
    d->view->resize(size);
}

void OverlayController::applyLayerShell()
{
#ifdef SURR_HAS_LAYERSHELL
    if (auto *layer = LayerShellQt::Window::get(d->view)) {
        // Overlay sits above normal windows and the panel.
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        // The most important point in the file: without keyboard, the
        // delivery's Ctrl+V goes to the user's application, not here.
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        // Anchor, margin and size depend on the appearance: applyGeometry().
        // Zero exclusive zone: reserves no space, does not push maximized windows.
        layer->setExclusiveZone(0);
        layer->setActivateOnShow(false);
        layer->setScope(QStringLiteral("surr-overlay"));
        // Deliberately FALSE. With true, LayerShellQt passes a null output in
        // get_layer_surface and lets KWin choose the "active screen" — which
        // is the focused window's, not the cursor's, and which in practice
        // pinned the capsule to the same monitor. Here the screen is chosen
        // explicitly in `moveToActiveScreen()`.
        layer->setWantsToBeOnActiveScreen(false);
    } else {
        qCWarning(SURR_UI) << "LayerShellQt unavailable; the capsule may be badly positioned";
    }
#endif
}

void OverlayController::showOnActiveScreen()
{
    if (!d->view) {
        return;
    }

    // `QCursor::pos()` does NOT work on Wayland: the compositor does not
    // expose the global pointer position to clients, and Qt returns (0,0) —
    // which is what made the capsule stick to the first monitor. The
    // supported way on Plasma is to ask KWin itself which output is active.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
        QStringLiteral("org.kde.KWin"), QStringLiteral("activeOutputName"));

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(message, 500), this);

    // Asynchronous on purpose: a blocking call here would run a nested event
    // loop and could reorder the portal's press/release signals. The local
    // reply arrives in a few milliseconds, well before the ~140 ms the
    // microphone takes to deliver the first sample.
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;

        QScreen *target = nullptr;
        if (!reply.isError()) {
            const QString name = reply.value();
            const auto screens = QGuiApplication::screens();
            for (QScreen *screen : screens) {
                if (screen->name() == name) {
                    target = screen;
                    break;
                }
            }
            if (!target) {
                qCDebug(SURR_UI) << "KWin indicated the output" << name
                                 << "but Qt has no QScreen with that name";
            }
        } else {
            // Outside Plasma the method does not exist; on X11 the cursor works.
            qCDebug(SURR_UI) << "activeOutputName unavailable:" << reply.error().name();
            target = QGuiApplication::screenAt(QCursor::pos());
        }

        placeOn(target ? target : QGuiApplication::primaryScreen());
        d->view->show();
        d->durationTimer->start();
    });
}

void OverlayController::placeOn(QScreen *screen)
{
    if (!screen || !d->view) {
        return;
    }

#ifdef SURR_HAS_LAYERSHELL
    if (auto *layer = LayerShellQt::Window::get(d->view)) {
        // In layer-shell the output is chosen when the surface is created;
        // calling setScreen() on an already created window moves nothing.
        // Destroying the surface (the capsule is hidden here) forces the
        // compositor to recreate it on the right output on the next show().
        if (d->surfaceScreen != screen) {
            qCDebug(SURR_UI) << "capsule changes screen:"
                             << (d->surfaceScreen ? d->surfaceScreen->name()
                                                  : QStringLiteral("(none)"))
                             << "->" << screen->name();
            d->view->destroy();
            d->view->setScreen(screen);
            layer->setScreen(screen);
            d->surfaceScreen = screen;
        }
        return; // the layer-shell margins take care of the position
    }
#endif

    // Without layer-shell (X11, or a compositor without the protocol) the
    // window still chooses its own position.
    d->surfaceScreen = screen;
    d->view->setScreen(screen);
    const QRect geometry = screen->availableGeometry();
    const QSize size = d->view->size();
    const int margin = qMax(0, d->margin);
    d->view->setPosition(geometry.x() + (geometry.width() - size.width()) / 2,
                         d->atTop ? geometry.y() + margin
                                  : geometry.y() + geometry.height() - size.height() - margin);
}

void OverlayController::setState(State state)
{
    d->state = state;
    if (d->view && d->view->rootObject()) {
        d->view->rootObject()->setProperty("state", static_cast<int>(state));
    }
}

void OverlayController::beginRecording()
{
    if (!d->view) {
        return;
    }
    d->dismissTimer->stop();
    d->clock.start();

    if (auto *root = d->view->rootObject()) {
        root->setProperty("message", QString());
        root->setProperty("seconds", 0.0);
        root->setProperty("level", 0.0);
        // The Plasma accent color and theme may have changed since the last
        // time: the automatic capsule follows the theme change without
        // restarting the daemon.
        root->setProperty("systemAccent", systemAccent());
        root->setProperty("systemDark", systemDark());
    }
    setState(State::Preparing);
    // show() happens when KWin answers which screen is active.
    showOnActiveScreen();
}

void OverlayController::markLive() { setState(State::Recording); }

void OverlayController::setLevel(float level)
{
    if (d->view && d->view->rootObject()) {
        d->view->rootObject()->setProperty("level", level);
    }
}

void OverlayController::showTranscribing()
{
    d->durationTimer->stop();
    setState(State::Transcribing);
}

void OverlayController::showSuccess(const QString &message)
{
    d->durationTimer->stop();
    if (d->view && d->view->rootObject()) {
        d->view->rootObject()->setProperty("message", message);
    }
    setState(State::Success);
    d->dismissTimer->start(kSuccessDismissMs);
}

void OverlayController::showError(const QString &message)
{
    d->durationTimer->stop();
    if (d->view && d->view->rootObject()) {
        d->view->rootObject()->setProperty("message", message);
    }
    setState(State::Error);
    // An error stays longer: it has to be readable.
    d->dismissTimer->start(kErrorDismissMs);
}

void OverlayController::showLoadingModel()
{
    d->durationTimer->stop();
    setState(State::LoadingModel);
}

void OverlayController::showRefining()
{
    d->durationTimer->stop();
    setState(State::Refining);
}

void OverlayController::showNotice(const QString &message)
{
    d->durationTimer->stop();
    if (d->view && d->view->rootObject()) {
        d->view->rootObject()->setProperty("message", message);
    }
    // The capsule may be hidden (cancellation from the command line before it
    // appears): a notice with no screen tells nobody anything.
    if (d->view && !d->view->isVisible()) {
        showOnActiveScreen();
    }
    setState(State::Notice);
    d->dismissTimer->start(kErrorDismissMs / 2);
}

void OverlayController::dismiss()
{
    d->dismissTimer->stop();
    d->durationTimer->stop();
    setState(State::Hidden);
    if (d->view) {
        d->view->hide();
        if (d->geometryPending) {
            pushAppearance();
            applyGeometry();
        }
    }
}

} // namespace surr
