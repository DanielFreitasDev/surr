#include "GlobalShortcutManager.h"

#include "PortalPaths.h"
#include "PortalRequest.h"
#include "PortalTypes.h"
#include "SurrDebug.h"

#include <KLocalizedString>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>

namespace surr {

namespace {
constexpr const char *kService = "org.freedesktop.portal.Desktop";
constexpr const char *kObject = "/org/freedesktop/portal/desktop";
constexpr const char *kIface = "org.freedesktop.portal.GlobalShortcuts";
constexpr const char *kSessionIface = "org.freedesktop.portal.Session";
} // namespace

struct GlobalShortcutManager::Private {
    QString session;
    QString preferredTrigger = QStringLiteral("Pause");
    QString triggerDescription;
    bool bound = false;
    bool keyDown = false;
    bool postProcessKeyDown = false;
    bool postProcessShortcut = false;
    bool cancelShortcut = false;
    // A bus signal subscription is a match rule by service name:
    // it survives a portal restart and is only done once.
    bool signalsConnected = false;
};

GlobalShortcutManager::GlobalShortcutManager(QObject *parent) : QObject(parent), d(new Private) {}

GlobalShortcutManager::~GlobalShortcutManager() { delete d; }

void GlobalShortcutManager::setPreferredTrigger(const QString &trigger)
{
    d->preferredTrigger = trigger;
}

bool GlobalShortcutManager::isBound() const { return d->bound; }
QString GlobalShortcutManager::triggerDescription() const { return d->triggerDescription; }

void GlobalShortcutManager::bind()
{
    if (!QDBusConnection::sessionBus().isConnected()) {
        Q_EMIT unavailable(i18n("The session bus is not available."));
        return;
    }
    createSession();
}

void GlobalShortcutManager::createSession()
{
    auto bus = QDBusConnection::sessionBus();

    // Subscribe before the session exists; filtering by handle is done in the slots.
    //
    // And only once: Qt refuses a duplicate subscription by returning `false`,
    // so a second bind() printed a failure warning that was no failure at
    // all; that is what showed up in the 2026-08-31 boot log, next to the
    // false portal restart.
    if (!d->signalsConnected) {
        const bool okActivated = bus.connect(
            QString::fromLatin1(kService), QString::fromLatin1(kObject),
            QString::fromLatin1(kIface), QStringLiteral("Activated"), this,
            SLOT(onActivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
        const bool okDeactivated = bus.connect(
            QString::fromLatin1(kService), QString::fromLatin1(kObject),
            QString::fromLatin1(kIface), QStringLiteral("Deactivated"), this,
            SLOT(onDeactivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
        bus.connect(QString::fromLatin1(kService), QString::fromLatin1(kObject),
                    QString::fromLatin1(kIface), QStringLiteral("ShortcutsChanged"), this,
                    SLOT(onShortcutsChanged(QDBusObjectPath, surr::PortalShortcutList)));

        if (!okActivated || !okDeactivated) {
            qCWarning(SURR_SHORTCUT)
                << "failed to connect portal signals: Activated=" << okActivated
                << "Deactivated=" << okDeactivated;
        } else {
            d->signalsConnected = true;
        }
    }

    QVariantMap options;
    options.insert(QStringLiteral("session_handle_token"), PortalPaths::makeToken("sc"));

    auto *req = PortalRequest::call(QString::fromLatin1(kIface), QStringLiteral("CreateSession"),
                                    {}, options, this);
    connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &r) {
        if (code != 0) {
            Q_EMIT unavailable(i18n("Could not create the shortcuts session."));
            return;
        }
        d->session = r.value(QStringLiteral("session_handle")).toString();
        QDBusConnection::sessionBus().connect(
            QString::fromLatin1(kService), d->session, QString::fromLatin1(kSessionIface),
            QStringLiteral("Closed"), this, SLOT(onSessionClosed(QVariantMap)));
        bindShortcuts();
    });
    connect(req, &PortalRequest::failed, this,
            [this](const QString &e) { Q_EMIT unavailable(e); });
}

PortalShortcutList GlobalShortcutManager::buildShortcutList(const QString &preferredTrigger,
                                                            bool postProcessShortcut, bool cancelShortcut)
{
    PortalShortcut dictate;
    dictate.id = QString::fromLatin1(kDictateId);
    dictate.meta.insert(QStringLiteral("description"), i18n("Hold to dictate"));
    if (!preferredTrigger.isEmpty()) {
        dictate.meta.insert(QStringLiteral("preferred_trigger"), preferredTrigger);
    }
    PortalShortcutList list{dictate};
    // No suggested trigger on purpose: KDE asks the user to choose, and a
    // suggested key could steal another application's.
    if (postProcessShortcut) {
        PortalShortcut s;
        s.id = QString::fromLatin1(kPostProcessId);
        s.meta.insert(QStringLiteral("description"), i18n("Dictate with post-processing"));
        list.append(s);
    }
    if (cancelShortcut) {
        PortalShortcut s;
        s.id = QString::fromLatin1(kCancelId);
        s.meta.insert(QStringLiteral("description"), i18n("Cancel dictation"));
        list.append(s);
    }
    return list;
}

void GlobalShortcutManager::setOptionalShortcuts(bool postProcess, bool cancel)
{
    if (d->postProcessShortcut == postProcess && d->cancelShortcut == cancel) {
        return;
    }
    d->postProcessShortcut = postProcess;
    d->cancelShortcut = cancel;
    if (d->session.isEmpty()) {
        return; // the next bind() already carries the new list
    }
    // A session accepts only one BindShortcuts: redo the session with the new list.
    // The old session's "Closed" notice is switched off first, otherwise it
    // would arrive later and delete the new session.
    QDBusConnection::sessionBus().disconnect(QString::fromLatin1(kService), d->session,
                                             QString::fromLatin1(kSessionIface), QStringLiteral("Closed"),
                                             this, SLOT(onSessionClosed(QVariantMap)));
    QDBusMessage close = QDBusMessage::createMethodCall(QString::fromLatin1(kService), d->session,
                                                        QString::fromLatin1(kSessionIface),
                                                        QStringLiteral("Close"));
    QDBusConnection::sessionBus().asyncCall(close);
    d->session.clear();
    d->bound = false;
    d->keyDown = false;
    d->postProcessKeyDown = false;
    createSession();
}

void GlobalShortcutManager::bindShortcuts()
{
    const PortalShortcutList shortcuts =
        buildShortcutList(d->preferredTrigger, d->postProcessShortcut, d->cancelShortcut);

    auto *req = PortalRequest::call(
        QString::fromLatin1(kIface), QStringLiteral("BindShortcuts"),
        {QVariant::fromValue(QDBusObjectPath(d->session)), QVariant::fromValue(shortcuts),
         QString()},
        {}, this);

    connect(req, &PortalRequest::finished, this, [this](uint code, const QVariantMap &r) {
        if (code != 0) {
            Q_EMIT unavailable(code == 1
                                   ? i18n("The global shortcut was not authorized.")
                                   : i18n("Could not register the shortcut."));
            return;
        }
        d->bound = true;
        PortalShortcutList bound;
        r.value(QStringLiteral("shortcuts")).value<QDBusArgument>() >> bound;
        applyShortcutList(bound);
        qCInfo(SURR_SHORTCUT) << "shortcut registered; trigger:" << d->triggerDescription;
        Q_EMIT boundChanged(true);
    });
    connect(req, &PortalRequest::failed, this,
            [this](const QString &e) { Q_EMIT unavailable(e); });
}

void GlobalShortcutManager::applyShortcutList(const PortalShortcutList &list)
{
    for (const PortalShortcut &shortcut : list) {
        if (shortcut.id == QLatin1String(kDictateId)) {
            const QString description = shortcut.triggerDescription();
            if (description != d->triggerDescription) {
                d->triggerDescription = description;
                Q_EMIT triggerDescriptionChanged(description);
            }
        }
    }
}

void GlobalShortcutManager::configure(const QString &parentWindow)
{
    if (d->session.isEmpty()) {
        return;
    }
    // No Request object: it is "fire and forget" (new in v2 of the interface).
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kService), QString::fromLatin1(kObject),
        QString::fromLatin1(kIface), QStringLiteral("ConfigureShortcuts"));
    msg.setArguments({QVariant::fromValue(QDBusObjectPath(d->session)), parentWindow,
                      QVariantMap{}});
    QDBusConnection::sessionBus().asyncCall(msg);
}

void GlobalShortcutManager::onActivated(const QDBusObjectPath &session, const QString &id,
                                        qulonglong, const QVariantMap &)
{
    qCDebug(SURR_SHORTCUT) << "Activated received: id=" << id
                           << "signal session=" << session.path()
                           << "our session=" << d->session << "keyDown=" << d->keyDown;
    if (session.path() != d->session) {
        return;
    }
    if (id == QLatin1String(kPostProcessId)) {
        if (!d->postProcessKeyDown) {
            d->postProcessKeyDown = true;
            Q_EMIT postProcessPressed();
        }
        return;
    }
    if (id == QLatin1String(kCancelId)) {
        Q_EMIT cancelPressed();
        return;
    }
    if (id != QLatin1String(kDictateId)) {
        return;
    }
    // Guard against repetition: if the compositor ever starts forwarding the
    // auto-repeat, it must not turn into several recordings.
    if (d->keyDown) {
        return;
    }
    d->keyDown = true;
    Q_EMIT pressed();
}

void GlobalShortcutManager::onDeactivated(const QDBusObjectPath &session, const QString &id,
                                          qulonglong, const QVariantMap &)
{
    qCDebug(SURR_SHORTCUT) << "Deactivated received: id=" << id
                           << "signal session=" << session.path()
                           << "our session=" << d->session << "keyDown=" << d->keyDown;
    if (session.path() != d->session) {
        return;
    }
    if (id == QLatin1String(kPostProcessId)) {
        if (d->postProcessKeyDown) {
            d->postProcessKeyDown = false;
            Q_EMIT postProcessReleased();
        }
        return;
    }
    if (id != QLatin1String(kDictateId)) {
        return;
    }
    if (!d->keyDown) {
        return; // release with no matching press
    }
    d->keyDown = false;
    Q_EMIT released();
}

void GlobalShortcutManager::onShortcutsChanged(const QDBusObjectPath &session,
                                               const surr::PortalShortcutList &shortcuts)
{
    if (session.path() != d->session) {
        return;
    }
    applyShortcutList(shortcuts);
}

void GlobalShortcutManager::onSessionClosed(const QVariantMap &)
{
    qCWarning(SURR_SHORTCUT) << "the shortcuts session was closed";
    d->session.clear();
    d->bound = false;
    d->keyDown = false;
    Q_EMIT boundChanged(false);
}

} // namespace surr
