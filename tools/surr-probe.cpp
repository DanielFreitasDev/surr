/**
 * Portal probe — validates, in the real environment, the two unknowns that
 * decide surr's architecture, before building on top of them:
 *
 *  1. Does the GlobalShortcuts portal's `Deactivated` arrive when the key is
 *     RELEASED? Without it there is no push-to-talk, only a single trigger.
 *  2. How many `Activated` signals arrive while the key is held?
 *     (KWin's auto-repeat must not turn into several recordings)
 *
 * Usage:  ./surr-probe        then hold and release the shortcut key.
 */
#include "PortalPaths.h"
#include "PortalRequest.h"
#include "PortalTypes.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QElapsedTimer>
#include <QTimer>

#include <cstdio>

using namespace surr;

namespace {
constexpr const char *kService = "org.freedesktop.portal.Desktop";
constexpr const char *kObject = "/org/freedesktop/portal/desktop";
constexpr const char *kShortcuts = "org.freedesktop.portal.GlobalShortcuts";
constexpr const char *kAppId = "br.com.cepify.Surr";

void say(const QString &s) { std::printf("%s\n", qPrintable(s)); std::fflush(stdout); }

class Probe : public QObject
{
    Q_OBJECT
public:
    void start()
    {
        registerPortalTypes();
        registerIdentity();
    }

private:
    void registerIdentity()
    {
        // The Registry interface sits on the portal's main object
        // (/org/freedesktop/portal/desktop), NOT on a path of its own —
        // verified by introspection on this machine.
        // It must be the FIRST call to the portal, at most once. Without it
        // the app_id comes from the systemd scope — which, when run from the
        // terminal, is Konsole's (that is what happened with the previous app).
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QString::fromLatin1(kService), QString::fromLatin1(kObject),
            QStringLiteral("org.freedesktop.host.portal.Registry"), QStringLiteral("Register"));
        msg.setArguments({QString::fromLatin1(kAppId), QVariantMap{}});

        auto *w = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(msg), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            w->deleteLater();
            const QDBusPendingReply<> reply = *w;
            if (reply.isError()) {
                say(QStringLiteral("[Registry] %1: %2")
                        .arg(reply.error().name(), reply.error().message()));
            } else {
                say(QStringLiteral("[Registry] app_id registered: %1")
                        .arg(QLatin1String(kAppId)));
            }
            createSession();
        });
    }

    void createSession()
    {
        // Subscribe to the signals before the session exists; we filter by handle.
        auto bus = QDBusConnection::sessionBus();
        bus.connect(QString::fromLatin1(kService), QString::fromLatin1(kObject),
                    QString::fromLatin1(kShortcuts), QStringLiteral("Activated"), this,
                    SLOT(onActivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
        bus.connect(QString::fromLatin1(kService), QString::fromLatin1(kObject),
                    QString::fromLatin1(kShortcuts), QStringLiteral("Deactivated"), this,
                    SLOT(onDeactivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));

        QVariantMap options;
        options.insert(QStringLiteral("session_handle_token"), PortalPaths::makeToken("sess"));

        auto *req = PortalRequest::call(QString::fromLatin1(kShortcuts),
                                        QStringLiteral("CreateSession"), {}, options, this);
        connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &r) {
            if (code != 0) {
                say(QStringLiteral("[CreateSession] refused, code %1").arg(code));
                qApp->exit(1);
                return;
            }
            m_session = r.value(QStringLiteral("session_handle")).toString();
            say(QStringLiteral("[CreateSession] ok: %1").arg(m_session));
            bindShortcuts();
        });
        connect(req, &PortalRequest::failed, this, [](const QString &e) {
            say(QStringLiteral("[CreateSession] failed: %1").arg(e));
            qApp->exit(1);
        });
    }

    void bindShortcuts()
    {
        PortalShortcut dictate;
        dictate.id = QStringLiteral("dictate");
        dictate.meta.insert(QStringLiteral("description"),
                            QStringLiteral("Hold to dictate"));
        // Format of the Freedesktop Shortcuts spec: an xkbcommon keysym name
        // without the XKB_KEY_ prefix, case-sensitive. It is only a
        // suggestion — the compositor/user decides the final trigger.
        dictate.meta.insert(QStringLiteral("preferred_trigger"), QStringLiteral("Pause"));

        PortalShortcutList list{dictate};

        auto *req = PortalRequest::call(
            QString::fromLatin1(kShortcuts), QStringLiteral("BindShortcuts"),
            {QVariant::fromValue(QDBusObjectPath(m_session)), QVariant::fromValue(list),
             QString()},
            {}, this);

        connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &r) {
            if (code != 0) {
                say(QStringLiteral("[BindShortcuts] refused, code %1 "
                                   "(1 = cancelled by the user)").arg(code));
                qApp->exit(1);
                return;
            }
            const auto arg = r.value(QStringLiteral("shortcuts")).value<QDBusArgument>();
            PortalShortcutList bound;
            arg >> bound;
            say(QStringLiteral("[BindShortcuts] ok, %1 shortcut(s):").arg(bound.size()));
            for (const auto &s : bound) {
                say(QStringLiteral("    id=%1  description=\"%2\"  trigger=\"%3\"")
                        .arg(s.id, s.description(), s.triggerDescription()));
            }
            say(QString());
            say(QStringLiteral("==> Now HOLD the shortcut key for ~2 s and RELEASE it."));
            say(QStringLiteral("    (Ctrl+C quits)"));
            say(QString());
        });
        connect(req, &PortalRequest::failed, this, [](const QString &e) {
            say(QStringLiteral("[BindShortcuts] failed: %1").arg(e));
            qApp->exit(1);
        });
    }

private Q_SLOTS:
    void onActivated(const QDBusObjectPath &session, const QString &id, qulonglong ts,
                     const QVariantMap &)
    {
        if (session.path() != m_session) return;
        ++m_activations;
        if (m_activations == 1) {
            m_held.start();
            m_firstTs = ts;
        }
        say(QStringLiteral("  ACTIVATED   id=%1  ts=%2  (#%3)")
                .arg(id).arg(ts).arg(m_activations));
    }

    void onDeactivated(const QDBusObjectPath &session, const QString &id, qulonglong ts,
                       const QVariantMap &)
    {
        if (session.path() != m_session) return;
        const qint64 localMs = m_held.isValid() ? m_held.elapsed() : -1;
        const qint64 portalMs = (m_firstTs && ts > m_firstTs)
            ? qint64((ts - m_firstTs) / 1000) : -1;

        say(QStringLiteral("  DEACTIVATED id=%1  ts=%2").arg(id).arg(ts));
        say(QString());
        say(QStringLiteral("  ===> RESULT: Deactivated ARRIVED on release."));
        say(QStringLiteral("       Activated received while held: %1")
                .arg(m_activations));
        say(QStringLiteral("       Time held: %1 ms (local) / %2 ms (portal timestamps)")
                .arg(localMs).arg(portalMs));
        say(QStringLiteral("       Push-to-talk through the portal: %1")
                .arg(m_activations == 1 ? QStringLiteral("FEASIBLE")
                                        : QStringLiteral("FEASIBLE, but requires collapsing repeats")));
        say(QString());
        m_activations = 0;
        m_firstTs = 0;
    }

private:
    QString m_session;
    int m_activations = 0;
    qulonglong m_firstTs = 0;
    QElapsedTimer m_held;
};
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // The core's messages go through i18n(); without a domain KI18n warns on
    // every one of them.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    QCoreApplication::setApplicationName(QStringLiteral("surr-probe"));

    Probe probe;
    probe.start();

    // Safety net: the probe is interactive, but must not stay alive forever.
    QTimer::singleShot(180'000, &app, [] {
        say(QStringLiteral("\nTimed out (3 min). Quitting."));
        qApp->quit();
    });
    return app.exec();
}

#include "surr-probe.moc"
