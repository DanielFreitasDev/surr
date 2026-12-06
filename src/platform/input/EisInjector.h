#pragma once

#include <QObject>

namespace surr {

/**
 * Sends keys through EIS/libei, the path the portal recommends today.
 *
 * It only emits the paste combination. The whole text is already on the
 * clipboard, so typing character by character would trade one solved
 * problem for several: Unicode, ABNT2 layout, dead keys, accents, speed.
 *
 * libei's queue is integrated into Qt's event loop through `QSocketNotifier`,
 * never through a polling timer, so the application does not spend CPU while idle.
 */
class EisInjector : public QObject
{
    Q_OBJECT
public:
    explicit EisInjector(QObject *parent = nullptr);
    ~EisInjector() override;

    /// Takes ownership of @p eisFd (coming from `RemoteDesktopSession::ready`).
    bool attach(int eisFd);
    void detach();

    /// True when there is a virtual keyboard ready to receive events.
    bool isReady() const;

    /// Emits Ctrl+V. The result arrives through `injected()`.
    void sendPaste();

    /// Emits Ctrl+Shift+V (pasting in terminals).
    void sendTerminalPaste();

Q_SIGNALS:
    void readyChanged(bool ready);
    void injected(bool ok, const QString &message);
    /// The EIS connection dropped; whoever listens must rebuild the portal session.
    void disconnected();

private Q_SLOTS:
    void onReadable();
    void onStep();

private:
    void drainEvents();
    void beginChord(bool withShift);
    void resolveKeycodes();

    struct Private;
    Private *d;
};

} // namespace surr
