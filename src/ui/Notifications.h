#pragma once

#include "surr_config.h"

#include <KNotification>
#include <QString>

namespace surr {

/// The surr notification events. Each one is an [Event/<id>] section of
/// data/surr.notifyrc; a new event goes there, here and in NotificationsTest.
enum class NotificationEvent {
    Notice, ///< "notification": notice.
    Error, ///< "error": failure.
    Update, ///< "update": new version available (0.9).
};

/// The event id in the notifyrc.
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
 * Every surr notification is born here, with the "surr" component.
 *
 * KNotification looks for the event in knotifications6/<component>.notifyrc
 * and, without a component, uses the app name: "Surr", which makes up the D-Bus
 * name (br.com.cepify.Surr). The installed file is surr.notifyrc, and Linux is
 * case-sensitive: no event was found, and KDE silently discarded every surr
 * notification since 0.1 ("No event config could be found"; measured on
 * 2026-12-03 on KNotifications 6.24, in the human test of the update,
 * docs/learning/bug-notifications-never-appeared.md).
 */
inline KNotification *newNotification(NotificationEvent event)
{
    auto *notification = new KNotification(notificationEventId(event), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral(SURR_APP_NAME));
    return notification;
}

} // namespace surr
