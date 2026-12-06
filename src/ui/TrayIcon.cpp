#include "TrayIcon.h"

#include "Notifications.h"

#include "surr_config.h"

#include <KLocalizedString>
#include <KNotification>
#include <KStatusNotifierItem>

#include <QAction>
#include <QMenu>

namespace surr {

struct TrayIcon::Private {
    KStatusNotifierItem *sni = nullptr;
    QAction *statusAction = nullptr;
    QAction *providerAction = nullptr;
    QAction *autostartAction = nullptr;
    QAction *authorizeAction = nullptr;
    QAction *modelAction = nullptr;
    QAction *copyLastAction = nullptr;
    QAction *pauseAction = nullptr;
    QAction *updateAction = nullptr;
    QAction *historyAction = nullptr;
    QAction *fileAction = nullptr;
    QAction *settingsAction = nullptr;
    QAction *quitAction = nullptr;
    QString providerName;
    QString trigger;
    QString detail;
    QString updateVersion;
    bool pasteAuthorized = false;
    Status status = Status::Idle;
    QMenu *menu = nullptr;
    QString icon;
};

TrayIcon::TrayIcon(QObject *parent, bool visible) : QObject(parent), d(new Private)
{
    if (visible) {
        d->sni = new KStatusNotifierItem(QStringLiteral(SURR_APP_ID), this);
        d->sni->setTitle(QStringLiteral(SURR_DISPLAY_NAME));
        d->sni->setCategory(KStatusNotifierItem::ApplicationStatus);
        d->sni->setStatus(KStatusNotifierItem::Passive);
        d->sni->setIconByName(QStringLiteral("audio-input-microphone"));
    }

    auto *menu = new QMenu();

    // First line: the state, for information only.
    d->statusAction = menu->addAction(QString());
    d->statusAction->setEnabled(false);

    d->providerAction = menu->addAction(QString());
    d->providerAction->setEnabled(false);

    d->modelAction = menu->addAction(QString());
    d->modelAction->setEnabled(false);
    d->modelAction->setVisible(false);

    // Only shown when a new version is available (0.9): the notification goes
    // away after a few seconds, and the item stays until the user decides.
    d->updateAction = menu->addAction(QIcon::fromTheme(QStringLiteral("system-software-update")), QString());
    d->updateAction->setVisible(false);
    connect(d->updateAction, &QAction::triggered, this, &TrayIcon::updateRequested);

    menu->addSeparator();

    d->copyLastAction = menu->addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), QString());
    d->copyLastAction->setEnabled(false);
    connect(d->copyLastAction, &QAction::triggered, this, &TrayIcon::copyLastRequested);

    d->historyAction = menu->addAction(QIcon::fromTheme(QStringLiteral("view-history")), QString());
    connect(d->historyAction, &QAction::triggered, this, &TrayIcon::historyRequested);

    d->fileAction = menu->addAction(QIcon::fromTheme(QStringLiteral("document-open")), QString());
    connect(d->fileAction, &QAction::triggered, this, &TrayIcon::fileRequested);

    d->pauseAction = menu->addAction(QString());
    d->pauseAction->setCheckable(true);
    connect(d->pauseAction, &QAction::toggled, this, &TrayIcon::historyPauseToggled);

    menu->addSeparator();

    d->settingsAction = menu->addAction(QIcon::fromTheme(QStringLiteral("configure")), QString());
    connect(d->settingsAction, &QAction::triggered, this, &TrayIcon::settingsRequested);

    d->authorizeAction = menu->addAction(QIcon::fromTheme(QStringLiteral("dialog-password")), QString());
    connect(d->authorizeAction, &QAction::triggered, this, &TrayIcon::authorizePasteRequested);

    d->autostartAction = menu->addAction(QString());
    d->autostartAction->setCheckable(true);
    connect(d->autostartAction, &QAction::toggled, this, &TrayIcon::autostartToggled);

    menu->addSeparator();
    d->quitAction = menu->addAction(QIcon::fromTheme(QStringLiteral("application-exit")), QString());
    connect(d->quitAction, &QAction::triggered, this, &TrayIcon::quitRequested);

    d->menu = menu;
    if (d->sni) {
        d->sni->setContextMenu(menu);
        // Clicking the icon opens the settings; a dictation app has no "main
        // window" to restore.
        d->sni->setAssociatedWindow(nullptr);
        connect(d->sni, &KStatusNotifierItem::activateRequested, this,
                [this](bool, const QPoint &) { Q_EMIT settingsRequested(); });
    }

    retranslate();
}

TrayIcon::~TrayIcon() { delete d; }

void TrayIcon::retranslate()
{
    d->copyLastAction->setText(i18n("Copy last transcription"));
    d->historyAction->setText(i18n("History…"));
    d->fileAction->setText(i18n("Transcribe file…"));
    d->pauseAction->setText(i18n("Pause history"));
    d->settingsAction->setText(i18n("Settings…"));
    d->autostartAction->setText(i18n("Start with the session"));
    d->quitAction->setText(i18n("Quit"));
    setPasteAuthorized(d->pasteAuthorized);
    setUpdateAvailable(d->updateVersion);
    if (!d->providerName.isEmpty()) {
        setProviderName(d->providerName);
    }
    setStatus(d->status, d->detail);
}

void TrayIcon::setStatus(Status status, const QString &detail)
{
    d->status = status;
    d->detail = detail;

    QString icon;
    KStatusNotifierItem::ItemStatus sniStatus = KStatusNotifierItem::Passive;
    switch (status) {
    case Status::Idle:
        icon = QStringLiteral("audio-input-microphone");
        d->statusAction->setText(i18n("Ready"));
        break;
    case Status::Recording:
        // Active while recording: the icon stands out in the tray.
        icon = QStringLiteral("media-record");
        sniStatus = KStatusNotifierItem::Active;
        d->statusAction->setText(i18n("Recording…"));
        break;
    case Status::Working:
        icon = QStringLiteral("view-refresh");
        sniStatus = KStatusNotifierItem::Active;
        d->statusAction->setText(i18n("Transcribing…"));
        break;
    case Status::Error:
        icon = QStringLiteral("dialog-warning");
        sniStatus = KStatusNotifierItem::NeedsAttention;
        d->statusAction->setText(detail.isEmpty() ? i18n("Error") : detail);
        break;
    case Status::Unconfigured:
        icon = QStringLiteral("dialog-warning");
        sniStatus = KStatusNotifierItem::NeedsAttention;
        d->statusAction->setText(i18n("Setup required"));
        break;
    }
    d->icon = icon;
    if (d->sni) {
        d->sni->setIconByName(icon);
        d->sni->setStatus(sniStatus);
    }
    rebuildTooltip();
}

void TrayIcon::setProviderName(const QString &name)
{
    d->providerName = name;
    d->providerAction->setText(i18n("Service: %1", name));
    rebuildTooltip();
}

void TrayIcon::setTriggerDescription(const QString &trigger)
{
    d->trigger = trigger;
    rebuildTooltip();
}

void TrayIcon::setAutostartEnabled(bool enabled)
{
    QSignalBlocker blocker(d->autostartAction);
    d->autostartAction->setChecked(enabled);
}

void TrayIcon::setPasteAuthorized(bool authorized)
{
    d->pasteAuthorized = authorized;
    d->authorizeAction->setText(authorized ? i18n("Reconfigure automatic paste…")
                                           : i18n("Authorize automatic paste…"));
}

void TrayIcon::setModelState(const QString &text)
{
    d->modelAction->setText(text);
    d->modelAction->setVisible(!text.isEmpty());
}

void TrayIcon::setHistoryPaused(bool paused)
{
    QSignalBlocker blocker(d->pauseAction);
    d->pauseAction->setChecked(paused);
}

void TrayIcon::setLastTranscriptionAvailable(bool available) { d->copyLastAction->setEnabled(available); }

QMenu *TrayIcon::menu() const { return d->menu; }

void TrayIcon::rebuildTooltip()
{
    // The real trigger comes from the compositor, not from the code: the user
    // may have changed the key in the System Settings.
    const QString hint = d->trigger.isEmpty()
        ? i18n("Shortcut not registered")
        : i18n("Hold %1 to dictate", d->trigger);
    if (d->sni) {
        d->sni->setToolTip(d->icon, QStringLiteral(SURR_DISPLAY_NAME), hint);
    }
}

void TrayIcon::setUpdateAvailable(const QString &version)
{
    d->updateVersion = version;
    d->updateAction->setText(i18n("Update to version %1…", version));
    d->updateAction->setVisible(!version.isEmpty());
}

void TrayIcon::notifyUpdateAvailable(const QString &version, const QString &installed, bool canInstall)
{
    if (!d->sni) {
        return; // test instance: nothing on the user's desktop
    }
    auto *notification = newNotification(NotificationEvent::Update);
    notification->setTitle(i18n("Surr %1 available", version));
    notification->setText(canInstall ? i18n("You are on version %1. The update only starts if you ask for it.", installed)
                                     : i18n("You are on version %1. Update the same way you installed it.", installed));
    notification->setIconName(QStringLiteral("system-software-update"));
    if (canInstall) {
        KNotificationAction *install = notification->addAction(i18n("Update"));
        connect(install, &KNotificationAction::activated, this, &TrayIcon::updateRequested);
    }
    KNotificationAction *notes = notification->addAction(i18n("What's new"));
    connect(notes, &KNotificationAction::activated, this, &TrayIcon::updateNotesRequested);
    KNotificationAction *skip = notification->addAction(i18n("Skip this version"));
    connect(skip, &KNotificationAction::activated, this, &TrayIcon::updateSkipRequested);
    notification->sendEvent();
}

void TrayIcon::notify(const QString &title, const QString &text, bool isError)
{
    // No tray icon (test instance), no notification either: it would show up
    // on the user's desktop.
    if (!d->sni) {
        return;
    }
    auto *notification = newNotification(isError ? NotificationEvent::Error : NotificationEvent::Notice);
    notification->setTitle(title);
    notification->setText(text);
    notification->setIconName(isError ? QStringLiteral("dialog-error")
                                      : QStringLiteral("audio-input-microphone"));
    notification->sendEvent();
}

} // namespace surr
