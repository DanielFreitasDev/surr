#include "TrayIcon.h"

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
    QString providerName;
    QString trigger;
    QString detail;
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

    // Primeira linha: o estado, só informativo.
    d->statusAction = menu->addAction(QString());
    d->statusAction->setEnabled(false);

    d->providerAction = menu->addAction(QString());
    d->providerAction->setEnabled(false);

    d->modelAction = menu->addAction(QString());
    d->modelAction->setEnabled(false);
    d->modelAction->setVisible(false);

    // Só aparece com versão nova disponível (0.9): o aviso some depois de uns
    // segundos, e o item fica até a pessoa decidir.
    d->updateAction = menu->addAction(QIcon::fromTheme(QStringLiteral("system-software-update")), QString());
    d->updateAction->setVisible(false);
    connect(d->updateAction, &QAction::triggered, this, &TrayIcon::updateRequested);

    menu->addSeparator();

    d->copyLastAction = menu->addAction(QIcon::fromTheme(QStringLiteral("edit-copy")),
                                        i18n("Copiar última transcrição"));
    d->copyLastAction->setEnabled(false);
    connect(d->copyLastAction, &QAction::triggered, this, &TrayIcon::copyLastRequested);

    QAction *history = menu->addAction(QIcon::fromTheme(QStringLiteral("view-history")), i18n("Histórico…"));
    connect(history, &QAction::triggered, this, &TrayIcon::historyRequested);

    QAction *file = menu->addAction(QIcon::fromTheme(QStringLiteral("document-open")),
                                    i18n("Transcrever arquivo…"));
    connect(file, &QAction::triggered, this, &TrayIcon::fileRequested);

    d->pauseAction = menu->addAction(i18n("Pausar o histórico"));
    d->pauseAction->setCheckable(true);
    connect(d->pauseAction, &QAction::toggled, this, &TrayIcon::historyPauseToggled);

    menu->addSeparator();

    QAction *settings = menu->addAction(QIcon::fromTheme(QStringLiteral("configure")),
                                        i18n("Configurações…"));
    connect(settings, &QAction::triggered, this, &TrayIcon::settingsRequested);

    d->authorizeAction = menu->addAction(QIcon::fromTheme(QStringLiteral("dialog-password")),
                                         i18n("Autorizar colagem automática…"));
    connect(d->authorizeAction, &QAction::triggered, this, &TrayIcon::authorizePasteRequested);

    d->autostartAction = menu->addAction(i18n("Iniciar com a sessão"));
    d->autostartAction->setCheckable(true);
    connect(d->autostartAction, &QAction::toggled, this, &TrayIcon::autostartToggled);

    menu->addSeparator();
    QAction *quit = menu->addAction(QIcon::fromTheme(QStringLiteral("application-exit")),
                                    i18n("Sair"));
    connect(quit, &QAction::triggered, this, &TrayIcon::quitRequested);

    d->menu = menu;
    if (d->sni) {
        d->sni->setContextMenu(menu);
        // Clicar no ícone abre as Configurações; um app de ditado não tem
        // "janela principal" para restaurar.
        d->sni->setAssociatedWindow(nullptr);
        connect(d->sni, &KStatusNotifierItem::activateRequested, this,
                [this](bool, const QPoint &) { Q_EMIT settingsRequested(); });
    }

    setStatus(Status::Idle);
}

TrayIcon::~TrayIcon() { delete d; }

void TrayIcon::setStatus(Status status, const QString &detail)
{
    d->status = status;
    d->detail = detail;

    QString icon;
    KStatusNotifierItem::ItemStatus sniStatus = KStatusNotifierItem::Passive;
    switch (status) {
    case Status::Idle:
        icon = QStringLiteral("audio-input-microphone");
        d->statusAction->setText(i18n("Pronto"));
        break;
    case Status::Recording:
        // Ativo enquanto grava: o ícone fica destacado na bandeja.
        icon = QStringLiteral("media-record");
        sniStatus = KStatusNotifierItem::Active;
        d->statusAction->setText(i18n("Gravando…"));
        break;
    case Status::Working:
        icon = QStringLiteral("view-refresh");
        sniStatus = KStatusNotifierItem::Active;
        d->statusAction->setText(i18n("Transcrevendo…"));
        break;
    case Status::Error:
        icon = QStringLiteral("dialog-warning");
        sniStatus = KStatusNotifierItem::NeedsAttention;
        d->statusAction->setText(detail.isEmpty() ? i18n("Erro") : detail);
        break;
    case Status::Unconfigured:
        icon = QStringLiteral("dialog-warning");
        sniStatus = KStatusNotifierItem::NeedsAttention;
        d->statusAction->setText(i18n("Configuração pendente"));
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
    d->providerAction->setText(i18n("Serviço: %1", name));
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
    d->authorizeAction->setText(authorized ? i18n("Reconfigurar colagem automática…")
                                           : i18n("Autorizar colagem automática…"));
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
    // O gatilho real vem do compositor, não está cravado no código: o
    // usuário pode ter trocado a tecla pelas Configurações do sistema.
    const QString hint = d->trigger.isEmpty()
        ? i18n("Atalho não registrado")
        : i18n("Segure %1 para ditar", d->trigger);
    if (d->sni) {
        d->sni->setToolTip(d->icon, QStringLiteral(SURR_DISPLAY_NAME), hint);
    }
}

void TrayIcon::setUpdateAvailable(const QString &version)
{
    d->updateAction->setText(i18n("Atualizar para a versão %1…", version));
    d->updateAction->setVisible(!version.isEmpty());
}

void TrayIcon::notifyUpdateAvailable(const QString &version, const QString &installed, bool canInstall)
{
    if (!d->sni) {
        return; // instância de teste: nada na área de trabalho do usuário
    }
    auto *notification = new KNotification(QStringLiteral("update"), KNotification::CloseOnTimeout);
    notification->setTitle(i18n("Surr %1 disponível", version));
    notification->setText(canInstall ? i18n("Você está na versão %1. A atualização só começa se você pedir.", installed)
                                     : i18n("Você está na versão %1. Atualize pelo mesmo caminho em que instalou.", installed));
    notification->setIconName(QStringLiteral("system-software-update"));
    if (canInstall) {
        KNotificationAction *install = notification->addAction(i18n("Atualizar"));
        connect(install, &KNotificationAction::activated, this, &TrayIcon::updateRequested);
    }
    KNotificationAction *notes = notification->addAction(i18n("Ver novidades"));
    connect(notes, &KNotificationAction::activated, this, &TrayIcon::updateNotesRequested);
    KNotificationAction *skip = notification->addAction(i18n("Pular esta versão"));
    connect(skip, &KNotificationAction::activated, this, &TrayIcon::updateSkipRequested);
    notification->sendEvent();
}

void TrayIcon::notify(const QString &title, const QString &text, bool isError)
{
    // Sem ícone na bandeja (instância de teste), também sem notificação: ela
    // apareceria na área de trabalho do usuário.
    if (!d->sni) {
        return;
    }
    auto *notification = new KNotification(
        isError ? QStringLiteral("error") : QStringLiteral("notification"),
        KNotification::CloseOnTimeout);
    notification->setTitle(title);
    notification->setText(text);
    notification->setIconName(isError ? QStringLiteral("dialog-error")
                                      : QStringLiteral("audio-input-microphone"));
    notification->sendEvent();
}

} // namespace surr
