#pragma once

#include "surr_config.h"

#include <KNotification>
#include <QString>

namespace surr {

/// Os eventos de notificação do surr. Cada um é uma seção [Event/<id>] do
/// data/surr.notifyrc; evento novo entra lá, aqui e no NotificationsTest.
enum class NotificationEvent {
    Notice, ///< "notification": aviso.
    Error, ///< "error": falha.
    Update, ///< "update": versão nova disponível (0.9).
};

/// O id do evento no notifyrc.
inline QString notificationEventId(NotificationEvent event)
{
    switch (event) {
    case NotificationEvent::Notice:
        return QStringLiteral("notification");
    case NotificationEvent::Error:
        return QStringLiteral("error");
    case NotificationEvent::Update:
        return QStringLiteral("update");
    }
    return {};
}

/**
 * Toda notificação do surr nasce aqui, com o componente "surr".
 *
 * O KNotification procura o evento em knotifications6/<componente>.notifyrc
 * e, sem componente, usa o nome do app: "Surr", que monta o nome do D-Bus
 * (br.com.cepify.Surr). O arquivo instalado é o surr.notifyrc, e o Linux
 * diferencia maiúsculas: nenhum evento era achado, e o KDE descartava toda
 * notificação do surr sem aviso, desde a 0.1 ("No event config could be
 * found"; medido em 2026-12-03 no KNotifications 6.24, na prova humana da
 * atualização, docs/learning/bug-notificacoes-nunca-apareciam.md).
 */
inline KNotification *newNotification(NotificationEvent event)
{
    auto *notification = new KNotification(notificationEventId(event), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral(SURR_APP_NAME));
    return notification;
}

} // namespace surr
