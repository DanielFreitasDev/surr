#include "RemoteDesktopSession.h"

#include "PortalPaths.h"
#include "PortalRequest.h"
#include "SurrDebug.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>

#include <unistd.h>

namespace surr {

namespace {
constexpr const char *kService = "org.freedesktop.portal.Desktop";
constexpr const char *kObject = "/org/freedesktop/portal/desktop";
constexpr const char *kRemoteDesktop = "org.freedesktop.portal.RemoteDesktop";
constexpr const char *kClipboard = "org.freedesktop.portal.Clipboard";
constexpr const char *kSessionIface = "org.freedesktop.portal.Session";

constexpr uint kDeviceKeyboard = 1;
constexpr uint kPersistUntilRevoked = 2;
} // namespace

struct RemoteDesktopSession::Private {
    QString sessionHandle;
    QString restoreToken;
    QString parentWindow;
    bool interactive = true;
    bool keyboard = false;
    bool clipboard = false;
    bool active = false;
    // `active` only becomes true at the end of the chain, when EIS connects;
    // until then a second open() would pass the guard and set up a parallel
    // session; see the comment in open().
    bool opening = false;
};

RemoteDesktopSession::RemoteDesktopSession(QObject *parent) : QObject(parent), d(new Private) {}

RemoteDesktopSession::~RemoteDesktopSession()
{
    close();
    delete d;
}

void RemoteDesktopSession::setRestoreToken(const QString &token) { d->restoreToken = token; }
QString RemoteDesktopSession::restoreToken() const { return d->restoreToken; }
bool RemoteDesktopSession::isActive() const { return d->active; }
bool RemoteDesktopSession::hasKeyboard() const { return d->keyboard; }
bool RemoteDesktopSession::hasClipboard() const { return d->clipboard; }
QString RemoteDesktopSession::sessionHandle() const { return d->sessionHandle; }

void RemoteDesktopSession::fail(const QString &message, bool userCancelled)
{
    qCWarning(SURR_PORTAL) << "RemoteDesktop:" << message;
    d->opening = false;
    d->active = false;
    Q_EMIT failed(message, userCancelled);
}

void RemoteDesktopSession::open(const QString &parentWindow, bool interactive)
{
    // Two sources ask for the session at startup: the warm-up by whoever
    // opened the wallet and the portal watchdog. `active` alone does not
    // break the tie: it only becomes true after CreateSession → SelectDevices
    // → RequestClipboard → Start → ConnectToEIS, which took 6 s on the
    // 2026-08-31 boot. In that interval both requests got through, and the
    // compositor refused the second one's EIS with "Session is already
    // connected", bringing down the permission the first had just won.
    if (d->active || d->opening) {
        return;
    }
    d->opening = true;
    d->parentWindow = parentWindow;
    d->interactive = interactive;
    d->keyboard = false;
    d->clipboard = false;

    if (!interactive && d->restoreToken.isEmpty()) {
        // Without a token there is no way to restore silently, and opening the
        // dialog by itself at startup would steal focus from whoever is typing.
        fail(QStringLiteral("No saved authorization for automatic pasting."));
        return;
    }

    QVariantMap options;
    options.insert(QStringLiteral("session_handle_token"), PortalPaths::makeToken("rd"));

    auto *req = PortalRequest::call(QString::fromLatin1(kRemoteDesktop),
                                    QStringLiteral("CreateSession"), {}, options, this);
    connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &r) {
        if (code != 0) {
            fail(QStringLiteral("Could not create the input session."), code == 1);
            return;
        }
        d->sessionHandle = r.value(QStringLiteral("session_handle")).toString();

        QDBusConnection::sessionBus().connect(
            QString::fromLatin1(kService), d->sessionHandle,
            QString::fromLatin1(kSessionIface), QStringLiteral("Closed"), this,
            SLOT(onSessionClosed(QVariantMap)));

        selectDevices();
    });
    connect(req, &PortalRequest::failed, this,
            [this](const QString &e) { fail(e); });
}

void RemoteDesktopSession::selectDevices()
{
    QVariantMap options;
    // `types` MUST be marshaled as `u`. Omitting it makes KDE grant
    // devices=0: a session with no keyboard, which only fails further down.
    options.insert(QStringLiteral("types"), QVariant::fromValue(kDeviceKeyboard));
    options.insert(QStringLiteral("persist_mode"), QVariant::fromValue(kPersistUntilRevoked));
    if (!d->restoreToken.isEmpty()) {
        options.insert(QStringLiteral("restore_token"), d->restoreToken);
    }

    auto *req = PortalRequest::call(
        QString::fromLatin1(kRemoteDesktop), QStringLiteral("SelectDevices"),
        {QVariant::fromValue(QDBusObjectPath(d->sessionHandle))}, options, this);

    connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &) {
        if (code != 0) {
            fail(QStringLiteral("The device selection was refused."), code == 1);
            return;
        }
        requestClipboard();
    });
    connect(req, &PortalRequest::failed, this, [this](const QString &e) { fail(e); });
}

void RemoteDesktopSession::requestClipboard()
{
    // No Request object: it is a direct call, and it must happen between
    // SelectDevices and Start.
    //
    // Why ask for the clipboard: a native Wayland client can only set the
    // selection with an input serial from a focused surface. surr's capsule
    // is a layer-shell with no focus at all, so QClipboard::setText() would
    // be silently discarded and Ctrl+V would paste the PREVIOUS content.
    // The portal has no such requirement.
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kService), QString::fromLatin1(kObject),
        QString::fromLatin1(kClipboard), QStringLiteral("RequestClipboard"));
    msg.setArguments({QVariant::fromValue(QDBusObjectPath(d->sessionHandle)), QVariantMap{}});

    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<> reply = *w;
        if (reply.isError()) {
            // Not fatal: we can go on without the portal clipboard and fall
            // back to QClipboard, which works when a window has focus.
            qCWarning(SURR_PORTAL)
                << "RequestClipboard refused:" << reply.error().name();
        } else {
            d->clipboard = true;
        }
        start();
    });
}

void RemoteDesktopSession::start()
{
    auto *req = PortalRequest::call(
        QString::fromLatin1(kRemoteDesktop), QStringLiteral("Start"),
        {QVariant::fromValue(QDBusObjectPath(d->sessionHandle)), d->parentWindow}, {}, this);

    connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &r) {
        if (code != 0) {
            fail(code == 1 ? QStringLiteral("Permission for automatic pasting refused.")
                           : QStringLiteral("Could not start the input session."),
                 code == 1);
            return;
        }

        // The token is single-use: Start returns a new one on every successful
        // restoration. Not saving the new one loses the permission next time.
        const QString token = r.value(QStringLiteral("restore_token")).toString();
        if (!token.isEmpty() && token != d->restoreToken) {
            d->restoreToken = token;
            Q_EMIT restoreTokenChanged(token);
        }

        const uint devices = r.value(QStringLiteral("devices")).toUInt();
        d->keyboard = (devices & kDeviceKeyboard) != 0;
        if (!d->keyboard) {
            fail(QStringLiteral("The portal did not grant keyboard access."));
            return;
        }
        if (r.contains(QStringLiteral("clipboard_enabled"))) {
            d->clipboard = r.value(QStringLiteral("clipboard_enabled")).toBool();
        }

        qCInfo(SURR_PORTAL) << "RemoteDesktop session started; keyboard=" << d->keyboard
                            << "clipboard=" << d->clipboard;
        connectToEis();
    });
    connect(req, &PortalRequest::failed, this, [this](const QString &e) { fail(e); });
}

void RemoteDesktopSession::connectToEis()
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kService), QString::fromLatin1(kObject),
        QString::fromLatin1(kRemoteDesktop), QStringLiteral("ConnectToEIS"));
    msg.setArguments({QVariant::fromValue(QDBusObjectPath(d->sessionHandle)), QVariantMap{}});

    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<QDBusUnixFileDescriptor> reply = *w;
        if (reply.isError()) {
            fail(QStringLiteral("The compositor refused the input connection (EIS): %1")
                     .arg(reply.error().message()));
            return;
        }

        // QDBusUnixFileDescriptor only LENDS the descriptor and closes it when
        // destroyed; libei takes ownership of what it receives. Without the
        // dup() it becomes a use-after-close, and the failure shows up
        // minutes later, not right away.
        const int borrowed = reply.value().fileDescriptor();
        const int owned = ::dup(borrowed);
        if (owned < 0) {
            fail(QStringLiteral("Could not duplicate the EIS descriptor."));
            return;
        }

        d->opening = false;
        d->active = true;
        qCInfo(SURR_PORTAL) << "EIS connected";
        Q_EMIT ready(owned);
    });
}

void RemoteDesktopSession::onSessionClosed(const QVariantMap &)
{
    qCInfo(SURR_PORTAL) << "RemoteDesktop session closed by the portal";
    d->sessionHandle.clear();
    d->opening = false;
    d->active = false;
    d->keyboard = false;
    d->clipboard = false;
    Q_EMIT closed();
}

void RemoteDesktopSession::close()
{
    if (d->sessionHandle.isEmpty()) {
        return;
    }
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kService), d->sessionHandle,
        QString::fromLatin1(kSessionIface), QStringLiteral("Close"));
    QDBusConnection::sessionBus().asyncCall(msg);

    d->sessionHandle.clear();
    d->opening = false;
    d->active = false;
    d->keyboard = false;
    d->clipboard = false;
}

} // namespace surr
