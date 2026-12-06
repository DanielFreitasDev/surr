#include "DeliveryCoordinator.h"

#include "ClipboardManager.h"
#include "EisInjector.h"
#include "SurrDebug.h"

#include <KLocalizedString>

#include <QClipboard>
#include <QGuiApplication>
#include <QTimer>

namespace surr {

struct DeliveryCoordinator::Private {
    ClipboardManager *clipboard = nullptr;
    EisInjector *injector = nullptr;
    bool autoPaste = true;
    bool terminalMode = false;
    int pasteDelayMs = 90;
    quint64 runId = 0;
    bool waiting = false;
};

DeliveryCoordinator::DeliveryCoordinator(ClipboardManager *clipboard, EisInjector *injector,
                                         QObject *parent)
    : QObject(parent), d(new Private)
{
    d->clipboard = clipboard;
    d->injector = injector;

    connect(clipboard, &ClipboardManager::succeeded, this, [this] {
        if (!d->waiting) {
            return;
        }
        const quint64 id = d->runId;

        if (!d->autoPaste) {
            d->waiting = false;
            Q_EMIT finished(id, false, i18n("Copied"));
            return;
        }
        if (!d->injector || !d->injector->isReady()) {
            d->waiting = false;
            Q_EMIT finished(id, false,
                            i18n("Copied — automatic pasting unavailable"));
            return;
        }

        // Short margin for the compositor to settle before the keys.
        QTimer::singleShot(d->pasteDelayMs, this, [this] {
            if (!d->waiting) {
                return;
            }
            if (d->terminalMode) {
                d->injector->sendTerminalPaste();
            } else {
                d->injector->sendPaste();
            }
        });
    });

    connect(clipboard, &ClipboardManager::failed, this, [this](const QString &message) {
        if (!d->waiting) {
            return;
        }
        // Last resort: QClipboard only works if the process has a surface with
        // focus, which is normally not the case. Still, trying is better than
        // losing the text.
        if (auto *cb = QGuiApplication::clipboard()) {
            cb->setText(d->clipboard->currentText());
        }
        d->waiting = false;
        qCWarning(SURR_PORTAL) << "clipboard through the portal failed:" << message;
        Q_EMIT failed(d->runId, i18n("Could not put the text on the clipboard."));
    });

    connect(injector, &EisInjector::injected, this, [this](bool ok, const QString &message) {
        if (!d->waiting) {
            return;
        }
        d->waiting = false;
        const quint64 id = d->runId;
        if (ok) {
            Q_EMIT finished(id, true, QString());
        } else {
            // The text is on the clipboard: this is a warning, not a loss.
            qCWarning(SURR_INJECT) << "paste failed:" << message;
            Q_EMIT finished(id, false,
                            i18n("The transcription was copied, but it could not be pasted "
                                 "automatically."));
        }
    });
}

void DeliveryCoordinator::setAutoPaste(bool enabled) { d->autoPaste = enabled; }
void DeliveryCoordinator::setTerminalMode(bool enabled) { d->terminalMode = enabled; }
void DeliveryCoordinator::setPasteDelayMs(int ms) { d->pasteDelayMs = qMax(0, ms); }

void DeliveryCoordinator::deliver(quint64 runId, const QString &text)
{
    d->runId = runId;
    d->waiting = true;

    if (!d->clipboard->isAvailable()) {
        if (auto *cb = QGuiApplication::clipboard()) {
            cb->setText(text);
        }
        d->waiting = false;
        Q_EMIT finished(runId, false,
                        i18n("Copied — allow pasting in Settings"));
        return;
    }

    d->clipboard->setText(text);
}

} // namespace surr
