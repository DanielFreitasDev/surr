#include "ControlClient.h"

#include "surr_config.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QRegularExpression>
#include <QTimer>

#include <cstdio>

namespace surr::ControlClient {

QString serviceName(const QString &instance)
{
    if (instance.isEmpty()) {
        return QStringLiteral(SURR_APP_ID);
    }
    QString safe = instance;
    safe.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")), QStringLiteral("_"));
    return QStringLiteral(SURR_APP_ID ".Instance_") + safe;
}

int run(const QString &command, bool postProcess, const QString &instance)
{
    QString method;
    QVariantList args;
    if (command == QLatin1String("start")) {
        method = QStringLiteral("startDictation");
        args << postProcess;
    } else if (command == QLatin1String("stop")) {
        method = QStringLiteral("stopDictation");
    } else if (command == QLatin1String("toggle")) {
        method = QStringLiteral("toggleDictation");
        args << postProcess;
    } else if (command == QLatin1String("cancel")) {
        method = QStringLiteral("cancelDictation");
    } else if (command == QLatin1String("status")) {
        method = QStringLiteral("status");
    } else {
        std::fprintf(stderr, "%s\n", qPrintable(i18n("Unknown control command")));
        return 2;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(serviceName(instance), QStringLiteral("/Control"),
                                                      QStringLiteral("br.com.cepify.Surr.Control"), method);
    msg.setArguments(args);
    // Never activate a daemon over D-Bus: with no daemon, the answer is "not
    // running", and it is the user who decides to start one.
    msg.setAutoStartService(false);

    int rc = 1;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 5000),
                                                QCoreApplication::instance());
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, QCoreApplication::instance(),
                     [&rc, command](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusMessage reply = w->reply();
        if (reply.type() == QDBusMessage::ErrorMessage) {
            const QString name = reply.errorName();
            if (name == QLatin1String("org.freedesktop.DBus.Error.ServiceUnknown")
                || name == QLatin1String("org.freedesktop.DBus.Error.NameHasNoOwner")) {
                std::fprintf(stderr, "%s\n", qPrintable(i18n("surr is not running")));
                rc = 3;
            } else {
                std::fprintf(stderr, "%s\n", qPrintable(i18n("surr replied with an error: %1", name)));
                rc = 1;
            }
        } else {
            if (command == QLatin1String("status") && !reply.arguments().isEmpty()) {
                std::printf("%s\n", qPrintable(reply.arguments().first().toString()));
            }
            rc = 0;
        }
        QCoreApplication::quit();
    });
    QCoreApplication::exec();
    return rc;
}

} // namespace surr::ControlClient
