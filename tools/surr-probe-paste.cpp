/**
 * Paste probe — validates the whole delivery chain in the real environment:
 *
 *   Registry.Register → RemoteDesktop.CreateSession → SelectDevices(teclado)
 *   → RequestClipboard → Start → ConnectToEIS → SetSelection → Ctrl+V
 *
 * The main unknown is the clipboard: a native Wayland client with no
 * focused window cannot set the selection through the usual path, and the
 * failure is silent. This probe proves whether the portal path solves it.
 *
 * Usage: ./surr-probe-paste
 *        Then open a text editor and leave the cursor in a field.
 */
#include "ClipboardManager.h"
#include "EisInjector.h"
#include "RemoteDesktopSession.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>

#include <cstdio>

using namespace surr;

namespace {
void say(const QString &s) { std::printf("%s\n", qPrintable(s)); std::fflush(stdout); }

/// Proof text (Portuguese on purpose, it is data): accents, cedilla, tilde,
/// emoji and multiple lines — everything that tends to break when typing
/// character by character.
QString proofText()
{
    return QStringLiteral(
        "Esse texto foi escrito usando o Surr\n"
        "Acentuação: ação, coração, português, ãõ, ç, áéíóú\n"
        "Símbolos e emoji: — ½ € 🎤 ✅");
}

QString tokenPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/remote-desktop.token");
}
} // namespace

class PasteProbe : public QObject
{
    Q_OBJECT
public:
    void start()
    {
        // Registry MUST come before any other call to the portal.
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.portal.Desktop"),
            QStringLiteral("/org/freedesktop/portal/desktop"),
            QStringLiteral("org.freedesktop.host.portal.Registry"),
            QStringLiteral("Register"));
        msg.setArguments({QStringLiteral("br.com.cepify.Surr"), QVariantMap{}});

        auto *w = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(msg), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            w->deleteLater();
            const QDBusPendingReply<> reply = *w;
            say(reply.isError()
                    ? QStringLiteral("[Registry] %1").arg(reply.error().message())
                    : QStringLiteral("[Registry] app_id = br.com.cepify.Surr"));
            openSession();
        });
    }

private:
    void openSession()
    {
        m_session = new RemoteDesktopSession(this);

        QFile f(tokenPath());
        if (f.open(QIODevice::ReadOnly)) {
            const QString token = QString::fromUtf8(f.readAll()).trimmed();
            if (!token.isEmpty()) {
                m_session->setRestoreToken(token);
                say(QStringLiteral("[Token] existing restore_token found"));
            }
        }

        connect(m_session, &RemoteDesktopSession::restoreTokenChanged, this,
                [](const QString &t) {
                    QFile out(tokenPath());
                    QDir().mkpath(QFileInfo(out).absolutePath());
                    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                        out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
                        out.write(t.toUtf8());
                        say(QStringLiteral("[Token] new restore_token saved "
                                           "(single use — always replace)"));
                    }
                });

        connect(m_session, &RemoteDesktopSession::failed, this,
                [](const QString &m, bool cancelled) {
                    say(QStringLiteral("[Session] FAILED: %1%2")
                            .arg(m, cancelled ? QStringLiteral(" (refused by the user)")
                                              : QString()));
                    qApp->exit(1);
                });

        connect(m_session, &RemoteDesktopSession::ready, this, &PasteProbe::onSessionReady);

        say(QStringLiteral("[Session] opening (a KDE dialog may appear)…"));
        m_session->open(QString(), /*interactive=*/true);
    }

    void onSessionReady(int eisFd)
    {
        say(QStringLiteral("[Session] ready — keyboard=%1 clipboard=%2")
                .arg(m_session->hasKeyboard() ? QStringLiteral("yes") : QStringLiteral("NO"),
                     m_session->hasClipboard() ? QStringLiteral("yes") : QStringLiteral("NO")));

        m_clipboard = new ClipboardManager(this);
        m_clipboard->setSession(m_session->sessionHandle());

        m_injector = new EisInjector(this);
        connect(m_injector, &EisInjector::readyChanged, this, [this](bool ready) {
            say(QStringLiteral("[EIS] virtual keyboard %1")
                    .arg(ready ? QStringLiteral("READY") : QStringLiteral("unavailable")));
            if (ready && !m_armed) {
                m_armed = true;
                publishAndCountdown();
            }
        });
        connect(m_injector, &EisInjector::injected, this, [this](bool ok, const QString &msg) {
            say(ok ? QStringLiteral("[EIS] Ctrl+V sent.")
                   : QStringLiteral("[EIS] failed: %1").arg(msg));
            say(QString());
            say(QStringLiteral("==> Check: did the proof text appear where the cursor was?"));
            say(QStringLiteral("==> And press Ctrl+V by hand somewhere else: the same"));
            say(QStringLiteral("    text should still be on the clipboard."));
            say(QStringLiteral("    (this probe stays alive for 60 s serving the clipboard)"));
            QTimer::singleShot(60'000, qApp, &QCoreApplication::quit);
        });

        if (!m_injector->attach(eisFd)) {
            say(QStringLiteral("[EIS] could not attach the descriptor"));
            qApp->exit(1);
        }
    }

    void publishAndCountdown()
    {
        connect(m_clipboard, &ClipboardManager::succeeded, this, [this] {
            say(QStringLiteral("[Clipboard] selection published by the portal."));
            say(QString());
            say(QStringLiteral("==> CLICK NOW in a text field (Kate, Konsole, "
                               "browser…)."));
            m_countdown = 14;
            tick();
        });
        connect(m_clipboard, &ClipboardManager::failed, this, [](const QString &m) {
            say(QStringLiteral("[Clipboard] FAILED: %1").arg(m));
            qApp->exit(1);
        });
        m_clipboard->setText(proofText());
    }

    void tick()
    {
        if (--m_countdown <= 0) {
            say(QStringLiteral("    sending Ctrl+V…"));
            m_injector->sendPaste();
            return;
        }
        say(QStringLiteral("    %1…").arg(m_countdown));
        QTimer::singleShot(1000, this, &PasteProbe::tick);
    }

    RemoteDesktopSession *m_session = nullptr;
    ClipboardManager *m_clipboard = nullptr;
    EisInjector *m_injector = nullptr;
    int m_countdown = 0;
    bool m_armed = false;
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // The core's messages go through i18n(); without a domain KI18n warns on
    // every one of them.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    QCoreApplication::setApplicationName(QStringLiteral("surr"));
    QCoreApplication::setOrganizationName(QStringLiteral("surr"));

    PasteProbe probe;
    probe.start();

    QTimer::singleShot(300'000, &app, [] {
        say(QStringLiteral("\nTimed out. Quitting."));
        qApp->quit();
    });
    return app.exec();
}

#include "surr-probe-paste.moc"
