#pragma once

#include <QObject>
#include <QString>

namespace surr {

class ClipboardManager;
class EisInjector;

/**
 * Delivers the text: clipboard first, paste afterwards.
 *
 * The order is mandatory and is what makes the main requirement work:
 *
 *  1. publishes the text to the clipboard (through the portal);
 *  2. **waits for the portal's confirmation**: not a timer, an answer, which
 *     really establishes a "happened before";
 *  3. waits a short margin for the compositor to settle;
 *  4. emits Ctrl+V in the application that had focus.
 *
 * If pasting fails, the text stays on the clipboard. A transcription is never
 * lost because of an application that ignores synthetic paste: the user can
 * always paste by hand.
 */
class DeliveryCoordinator : public QObject
{
    Q_OBJECT
public:
    DeliveryCoordinator(ClipboardManager *clipboard, EisInjector *injector,
                        QObject *parent = nullptr);

    void setAutoPaste(bool enabled);
    void setTerminalMode(bool enabled);
    void setPasteDelayMs(int ms);

    /// Delivers @p text. The result arrives through `finished()` or `failed()`.
    void deliver(quint64 runId, const QString &text);

Q_SIGNALS:
    /// @p pasted false = only copied (pasting unavailable or turned off).
    void finished(quint64 runId, bool pasted, const QString &note);
    void failed(quint64 runId, const QString &message);

private:
    struct Private;
    Private *d;
};

} // namespace surr
