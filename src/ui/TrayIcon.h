#pragma once

#include <QObject>
#include <QString>

class KStatusNotifierItem;
class QAction;
class QMenu;

namespace surr {

/**
 * The tray icon.
 *
 * `KStatusNotifierItem`, not `QSystemTrayIcon`: SNI runs over D-Bus and is the
 * native tray protocol of Plasma on Wayland.
 */
class TrayIcon : public QObject
{
    Q_OBJECT
public:
    enum class Status { Idle, Recording, Working, Error, Unconfigured };

    /// With @p visible false the icon is not registered in the tray (test
    /// instance: a second icon would show up in the user's tray). The menu
    /// exists all the same, for the menu tests.
    explicit TrayIcon(QObject *parent = nullptr, bool visible = true);
    ~TrayIcon() override;

    void setStatus(Status status, const QString &detail = QString());
    void setProviderName(const QString &name);
    void setTriggerDescription(const QString &trigger);
    void setAutostartEnabled(bool enabled);
    void setPasteAuthorized(bool authorized);
    /// The local model line ("loaded on the GPU", "idle"); empty hides it.
    void setModelState(const QString &text);
    void setHistoryPaused(bool paused);
    /// Enables "Copy last transcription".
    void setLastTranscriptionAvailable(bool available);
    /// "Update to version X…" (0.9); empty hides the item.
    void setUpdateAvailable(const QString &version);

    /// The menu, for the tests.
    QMenu *menu() const;

    /// Re-reads every text in the current interface language (after
    /// InterfaceLanguage::apply()).
    void retranslate();

    /// A system notification, used for errors when there is no overlay.
    void notify(const QString &title, const QString &text, bool isError = false);
    /// New-version notice (0.9), with Update (only if @p canInstall), What's
    /// new and Skip this version. It has its own event in the notifyrc, so the
    /// System Settings can mute or adjust just this notice.
    void notifyUpdateAvailable(const QString &version, const QString &installed, bool canInstall);

Q_SIGNALS:
    void settingsRequested();
    void authorizePasteRequested();
    void autostartToggled(bool enabled);
    void quitRequested();
    void copyLastRequested();
    void historyRequested();
    void fileRequested();
    void historyPauseToggled(bool paused);
    void updateRequested();
    void updateNotesRequested();
    void updateSkipRequested();

private:
    void rebuildTooltip();

    struct Private;
    Private *d;
};

} // namespace surr
