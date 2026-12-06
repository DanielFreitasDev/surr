#pragma once

#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace surr {

struct UpdateSource;

class Settings;
class TrayIcon;

/**
 * The update, daemon side (0.9): finds out whether this surr came from the
 * .deb, checks every hour (`UpdatePolicy`), notifies the same version at most
 * twice a day and, when the user asks, downloads the new version and the one
 * to roll back to (`UpdateDownloader`) and hands over to the supervisor
 * (`surr --update-apply`).
 *
 * The supervisor is born from the binary that is on disk right now, this
 * version's: it drives the swap and the rollback even if the new version does
 * not come up. From here on this daemon only exits, when the supervisor asks
 * (`quitForUpdate`) and the dictation in progress finishes.
 *
 * The states (`idle`, `checking`, `up-to-date`, `available`, `preparing`,
 * `installing`, `failed`) are stable text: they cross D-Bus to the window.
 */
class UpdateManager : public QObject
{
    Q_OBJECT
public:
    UpdateManager(Settings *settings, TrayIcon *tray, QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~UpdateManager() override;

    /// Finds out how surr was installed and schedules the first check.
    void start();
    /// `Updates/checkAutomatically`, re-read on every save of the Settings.
    /// Off: no connection, no notice, no item in the tray.
    void setAutomatic(bool enabled);
    /// "Check now": works even with the automatic check turned off.
    void checkNow();
    void install();
    void skip();
    void openNotes();
    /// The state as stable JSON, for D-Bus.
    QString statusJson() const;
    /// For the tests: the releases come from @p source, the installed surr is
    /// the package @p package and the supervisor is the program
    /// @p supervisor, without the discovery (the test binary is never the
    /// package's) and with nothing scheduled or notified: the test drives.
    void startForTest(const UpdateSource &source, const QString &package, const QString &supervisor);

    /// The marker the supervisor writes before installing and deletes at the
    /// end (`~/.local/share/surr/atualizacao-pendente.json`): versions, the
    /// history copy and its PID. It is left behind if the update stopped
    /// halfway.
    static QString pendingMarkerPath();
    /// The folder of the update downloads (`~/.cache/surr/atualizacao`).
    static QString cacheRoot();
    /// Puts the history back to the copy in @p snapshotDir (the database, the WAL and the SHM).
    static bool restoreHistorySnapshot(const QString &snapshotDir);
    /// At daemon startup, before opening the history: resolves the marker of
    /// an update that stopped halfway (the boot undid it, or the supervisor
    /// died). Returns the notice for the user, or empty. With the supervisor
    /// alive (the new daemon coming up in the middle of the swap), it touches
    /// nothing.
    static QString resolvePendingUpdate();

Q_SIGNALS:
    void statusChanged(const QString &json);

private:
    void probe();
    void runCheck(bool manual);
    void scheduleNext();
    void setState(const QString &state);
    QString installedVersion() const;

    struct Private;
    Private *d;
};

} // namespace surr
