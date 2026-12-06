#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>

namespace surr {

/**
 * A call to the portal that returns a Request object.
 *
 * The order here is the reason the class exists: the constructor generates
 * the `handle_token`, predicts the Request path, **connects the `Response`
 * signal** and only then fires the asynchronous call. Connecting afterwards
 * loses the signal when the portal answers quickly: a failure that shows up
 * as a hang, not as an error.
 */
class PortalRequest : public QObject
{
    Q_OBJECT
public:
    /**
     * @param interface  e.g. "org.freedesktop.portal.GlobalShortcuts"
     * @param method     e.g. "CreateSession"
     * @param args       arguments before the options dictionary
     * @param options    options; `handle_token` is added here
     */
    static PortalRequest *call(const QString &interface,
                               const QString &method,
                               const QVariantList &args,
                               QVariantMap options,
                               QObject *parent = nullptr);

    /// Safety timeout; default 120 s (dialogs wait for the user).
    void setTimeout(int ms);

Q_SIGNALS:
    /// @p response: 0 = success, 1 = canceled by the user, 2 = other error.
    void finished(uint response, const QVariantMap &results);
    void failed(const QString &error);

private Q_SLOTS:
    // Connected with the old syntax (SLOT macro) because the signal comes from
    // an object path known only at runtime.
    void onResponse(uint response, const QVariantMap &results);

private:
    explicit PortalRequest(QObject *parent);

    struct Private;
    Private *d;
};

} // namespace surr
