#pragma once

#include <QObject>
#include <QString>

namespace surr {

/**
 * The portal's RemoteDesktop session, keyboard only, with clipboard.
 *
 * The order of the calls is mandatory and not obvious:
 *
 *   CreateSession
 *   → SelectDevices(types=KEYBOARD, persist_mode=2, restore_token?)
 *   → RequestClipboard          ← must come BEFORE Start
 *   → Start                     ← this is where the dialog shows up
 *   → store the NEW restore_token (it is single-use and rotates every session)
 *   → ConnectToEIS              ← before any clipboard traffic
 *
 * Two details that cost dearly if ignored:
 *
 * - KDE's backend refuses `ConnectToEIS` on a session already "enabled" by
 *   the legacy `NotifyKeyboard*` path. This code never uses `NotifyKeyboard*`,
 *   and calls EIS before the clipboard as an additional safeguard.
 * - The clipboard flag goes into the `restore_token`. Changing whether we ask
 *   for the clipboard invalidates all stored tokens and forces a new dialog.
 *   Locked decision: **always ask for the clipboard**.
 */
class RemoteDesktopSession : public QObject
{
    Q_OBJECT
public:
    explicit RemoteDesktopSession(QObject *parent = nullptr);
    ~RemoteDesktopSession() override;

    /// Restore token stored from a previous session (may be empty).
    void setRestoreToken(const QString &token);
    QString restoreToken() const;

    /**
     * Opens the session.
     * @param parentWindow  "" for a free-standing dialog, or "wayland:<handle>".
     * @param interactive   false only tries to restore; if there is no valid
     *                      token, it fails instead of opening a dialog. It is
     *                      the mode used at startup, to never steal focus by itself.
     */
    void open(const QString &parentWindow = QString(), bool interactive = true);

    void close();

    bool isActive() const;
    bool hasKeyboard() const;
    bool hasClipboard() const;
    QString sessionHandle() const;

Q_SIGNALS:
    /// Session ready. @p eisFd is already a dup() owned by the caller.
    void ready(int eisFd);
    /// Failed or was refused. @p userCancelled tells a refusal from an error.
    void failed(const QString &message, bool userCancelled);
    /// A new token was issued and must be persisted.
    void restoreTokenChanged(const QString &token);
    /// The session died (portal restarted, user revoked).
    void closed();

private Q_SLOTS:
    /// The session died on the other side: portal restarted or permission revoked.
    void onSessionClosed(const QVariantMap &details);

private:
    void selectDevices();
    void requestClipboard();
    void start();
    void connectToEis();
    void fail(const QString &message, bool userCancelled = false);

    struct Private;
    Private *d;
};

} // namespace surr
