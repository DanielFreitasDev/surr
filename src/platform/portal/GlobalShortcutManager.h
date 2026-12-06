#pragma once

#include "PortalTypes.h"

#include <QDBusObjectPath>
#include <QObject>
#include <QString>

namespace surr {

/**
 * Push-to-talk global shortcut through the GlobalShortcuts v2 portal.
 *
 * Measured on this machine: `Activated` and `Deactivated` arrive on press
 * and on release, and holding for 1.08 s produces **one** `Activated`: KWin
 * sends the repeat through another signal, which the portal does not forward.
 *
 * Two things the measurement also showed:
 *
 * - The portal's timestamps come **zeroed** in this KDE build. The key's
 *   duration is measured by a local `QElapsedTimer`; using the timestamp would
 *   make every dictation read as zero duration and be discarded.
 * - The compositor decides the final trigger. `preferred_trigger` is only a
 *   suggestion, so the interface shows `triggerDescription()`, never "Pause"
 *   hard-coded in the code.
 */
class GlobalShortcutManager : public QObject
{
    Q_OBJECT
public:
    static constexpr const char *kDictateId = "dictate";
    // 0.2: optional shortcuts. They only enter BindShortcuts when turned on:
    // every new registered shortcut makes KDE ask the user.
    static constexpr const char *kPostProcessId = "dictate_refine";
    static constexpr const char *kCancelId = "cancel";

    /// The list that goes to the portal. With the optionals off it is exactly
    /// the 0.1.0 one (proved in a test and in the `default-shortcuts` check).
    static PortalShortcutList buildShortcutList(const QString &preferredTrigger,
                                                bool postProcessShortcut, bool cancelShortcut);

    explicit GlobalShortcutManager(QObject *parent = nullptr);
    ~GlobalShortcutManager() override;

    /// Initial suggestion, in the Freedesktop Shortcuts spec format.
    void setPreferredTrigger(const QString &trigger);

    void bind();

    /// Turns the optional shortcuts on or off. With the session already open,
    /// it redoes the session so the portal receives the new list.
    void setOptionalShortcuts(bool postProcess, bool cancel);

    /// Opens the system screen for the user to change the shortcut.
    void configure(const QString &parentWindow = QString());

    bool isBound() const;
    /// Readable text of the trigger actually in effect.
    QString triggerDescription() const;

Q_SIGNALS:
    void pressed();
    void released();
    /// 0.2: the "dictate with post-processing" shortcut.
    void postProcessPressed();
    void postProcessReleased();
    /// 0.2: the "cancel" shortcut.
    void cancelPressed();
    void boundChanged(bool bound);
    void triggerDescriptionChanged(const QString &description);
    void unavailable(const QString &reason);

private Q_SLOTS:
    void onActivated(const QDBusObjectPath &session, const QString &id, qulonglong timestamp,
                     const QVariantMap &options);
    void onDeactivated(const QDBusObjectPath &session, const QString &id, qulonglong timestamp,
                       const QVariantMap &options);
    void onShortcutsChanged(const QDBusObjectPath &session,
                            const surr::PortalShortcutList &shortcuts);
    void onSessionClosed(const QVariantMap &details);

private:
    void createSession();
    void bindShortcuts();
    void applyShortcutList(const PortalShortcutList &shortcuts);

    struct Private;
    Private *d;
};

} // namespace surr
