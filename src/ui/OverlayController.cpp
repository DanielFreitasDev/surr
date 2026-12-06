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
/// Distância da cápsula até a borda de baixo da tela, herdada do aplicativo
/// anterior: a janela ficava a 66 px da borda, e a cápsula, 8 px dentro dela.
constexpr int kBottomGap = 74;
/// Em cima, mais perto da borda: lá raramente há painel.
constexpr int kTopGap = 48;
/// Tamanho da janela até o QML informar a moldura (o mesmo de Styles.js).
constexpr QSize kFallbackCanvas(560, 144);
constexpr int kFallbackInset = 24;
constexpr int kSuccessDismissMs = 1100;
constexpr int kErrorDismissMs = 4200;

QColor systemAccent()
{
    // No daemon (Plasma), o destaque da paleta é a cor de destaque escolhida
    // nas Configurações do Sistema.
    return QGuiApplication::palette().color(QPalette::Highlight);
}

bool systemDark()
{
    // A mesma regra da janela de Configurações (Brand.isDark sobre o fundo
    // do tema): a cápsula automática e a janela nunca discordam.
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
    /// Tela em que a superfície foi criada. Guardada por nós porque, sob
    /// layer-shell, `QWindow::screen()` nem sempre reflete a saída real.
    QScreen *surfaceScreen = nullptr;
    CapsuleAppearance appearance;
    /// Tamanho ou posição mudaram com a cápsula na tela: aplica ao sumir.
    bool geometryPending = false;
    /// A geometria aplicada por último (para não recriar a superfície à toa).
    QSize canvas;
    bool atTop = false;
    int margin = -1;
};

OverlayController::OverlayController(QObject *parent) : QObject(parent), d(new Private)
{
    // Monitor desconectado no meio do uso: esquecer a tela guardada força a
    // superfície a ser recriada na próxima gravação.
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

    // Nem foco, nem entrada de mouse: a cápsula é puramente informativa.
    d->view->setFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                      | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput
                      | Qt::Tool);

    // The capsule's texts use KI18n.i18n(), which needs KDE's translation
    // context in this engine too.
    KLocalization::setupLocalizedContext(d->view->engine());
    d->view->setSource(QUrl(QStringLiteral("qrc:/qt/qml/surr/qml/Overlay.qml")));
    if (d->view->status() != QQuickView::Ready) {
        qCWarning(SURR_UI) << "não foi possível carregar o QML da cápsula:"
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
        return; // o initialize() aplica
    }
    // Tamanho e posição recriam a superfície: com a cápsula na tela, ela
    // piscaria no meio do ditado. Estilo e cor podem valer já. Uma mudança
    // que já está esperando continua esperando, mesmo que a de agora seja
    // só de cor (achado da revisão: a segunda chamada aplicava a primeira).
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
    // A moldura vem do QML (Styles.js): o tamanho de cada opção mora num
    // lugar só, e a prévia das Configurações usa a mesma conta.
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
    // A janela é maior que a cápsula (folga para brilho e sombra): a margem
    // desconta a folga, e a cápsula fica sempre à mesma distância da borda.
    const int margin = qMax(0, (top ? kTopGap : kBottomGap) - inset);
    if (size == d->canvas && top == d->atTop && margin == d->margin) {
        return;
    }
    d->canvas = size;
    d->atTop = top;
    d->margin = margin;

#ifdef SURR_HAS_LAYERSHELL
    if (auto *layer = LayerShellQt::Window::get(d->view)) {
        // Numa superfície já criada, tamanho e âncora novos não pegam de
        // forma confiável: destruí-la (a cápsula está oculta aqui) força o
        // compositor a recriá-la no próximo show(), como na troca de tela.
        // Destrói ANTES do resize: com a superfície viva, o resize só vale
        // quando a plataforma confirma, e destruí-la antes disso perdia o
        // tamanho novo (pego pelo OverlayAppearanceTest).
        d->view->destroy();
        d->surfaceScreen = nullptr;
        // Ancorar só numa borda; ancorar nas quatro (o padrão) faria a
        // cápsula esticar pela tela inteira.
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
        // Overlay fica acima das janelas normais e do painel.
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        // O ponto mais importante do arquivo: sem teclado, o Ctrl+V da
        // entrega vai para o aplicativo do usuário, não para cá.
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        // Âncora, margem e tamanho dependem da aparência: applyGeometry().
        // Zona exclusiva zero: não reserva espaço, não empurra maximizadas.
        layer->setExclusiveZone(0);
        layer->setActivateOnShow(false);
        layer->setScope(QStringLiteral("surr-overlay"));
        // Deliberadamente FALSE. Com true, o LayerShellQt passa uma saída
        // nula no get_layer_surface e deixa o KWin escolher a "tela ativa"
        // — que é a da janela em foco, não a do cursor, e que na prática
        // prendia a cápsula sempre no mesmo monitor. Aqui a tela é escolhida
        // explicitamente em `moveToActiveScreen()`.
        layer->setWantsToBeOnActiveScreen(false);
    } else {
        qCWarning(SURR_UI) << "LayerShellQt indisponível; a cápsula pode ficar mal posicionada";
    }
#endif
}

void OverlayController::showOnActiveScreen()
{
    if (!d->view) {
        return;
    }

    // `QCursor::pos()` NÃO funciona no Wayland: o compositor não expõe a
    // posição global do ponteiro aos clientes, e o Qt devolve (0,0) — foi o
    // que fez a cápsula ficar presa no primeiro monitor. O caminho suportado
    // no Plasma é perguntar ao próprio KWin qual é a saída ativa.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
        QStringLiteral("org.kde.KWin"), QStringLiteral("activeOutputName"));

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(message, 500), this);

    // Assíncrono de propósito: uma chamada bloqueante aqui rodaria um event
    // loop aninhado e poderia reordenar os sinais de press/release do portal.
    // A resposta local chega em poucos milissegundos, bem antes dos ~140 ms
    // que o microfone leva para entregar a primeira amostra.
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
                qCDebug(SURR_UI) << "KWin indicou a saída" << name
                                 << "mas o Qt não tem QScreen com esse nome";
            }
        } else {
            // Fora do Plasma o método não existe; no X11 o cursor funciona.
            qCDebug(SURR_UI) << "activeOutputName indisponível:" << reply.error().name();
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
        // No layer-shell a saída é escolhida quando a superfície é criada;
        // chamar setScreen() numa janela já criada não move nada. Destruir a
        // superfície (a cápsula está oculta aqui) força o compositor a
        // recriá-la na saída certa no próximo show().
        if (d->surfaceScreen != screen) {
            qCDebug(SURR_UI) << "cápsula muda de tela:"
                             << (d->surfaceScreen ? d->surfaceScreen->name()
                                                  : QStringLiteral("(nenhuma)"))
                             << "->" << screen->name();
            d->view->destroy();
            d->view->setScreen(screen);
            layer->setScreen(screen);
            d->surfaceScreen = screen;
        }
        return; // as margens do layer-shell cuidam da posição
    }
#endif

    // Sem layer-shell (X11, ou compositor sem o protocolo) a janela ainda
    // escolhe a própria posição.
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
        // A cor de destaque e o tema do Plasma podem ter mudado desde a
        // última vez: a cápsula automática acompanha a troca de tema sem
        // reiniciar o daemon.
        root->setProperty("systemAccent", systemAccent());
        root->setProperty("systemDark", systemDark());
    }
    setState(State::Preparing);
    // O show() acontece quando o KWin responder qual é a tela ativa.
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
    // Erro fica mais tempo: precisa dar para ler.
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
    // A cápsula pode estar oculta (cancelamento pela linha de comando antes
    // de ela aparecer): um aviso sem tela não diz nada a ninguém.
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
