#pragma once

#include <QDBusArgument>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

namespace surr {

/**
 * An item of `a(sa{sv})`: the type that `BindShortcuts` receives and that
 * `ShortcutsChanged` returns.
 *
 * QtDBus has no built-in mapping for struct(string, vardict), so the
 * streaming operators below are mandatory. Without them the call fails with
 * a signature error that does not say what is wrong.
 */
struct PortalShortcut {
    QString id;
    QVariantMap meta; ///< description, preferred_trigger, trigger_description

    QString description() const
    {
        return meta.value(QStringLiteral("description")).toString();
    }
    /// Readable text of the real trigger, decided by the compositor.
    QString triggerDescription() const
    {
        return meta.value(QStringLiteral("trigger_description")).toString();
    }
};

using PortalShortcutList = QList<PortalShortcut>;

QDBusArgument &operator<<(QDBusArgument &arg, const PortalShortcut &shortcut);
const QDBusArgument &operator>>(const QDBusArgument &arg, PortalShortcut &shortcut);

/// Call once at startup, before any call to the portal.
void registerPortalTypes();

} // namespace surr

Q_DECLARE_METATYPE(surr::PortalShortcut)
Q_DECLARE_METATYPE(surr::PortalShortcutList)
