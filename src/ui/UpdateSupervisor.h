#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QApplication;

namespace surr {

/**
 * The update supervisor (0.9): the `surr --update-apply` process, which the
 * daemon starts from its own binary (the current version's) before any
 * installation. It drives the transaction with the root helper and decides
 * whether to confirm or roll back:
 *
 *  1. starts `pkexec surr-update-helper apply …` (the password dialog) and
 *     waits for `ready` (everything checked on the root side);
 *  2. asks the current daemon to quit after the dictation in progress and
 *     waits for its name to vanish from the bus; copies the history; sends
 *     `install`;
 *  3. with `installed`, checks the files (`surr --version`, engine selftest),
 *     starts the new daemon and requires `health()` ready, the right version
 *     and the shortcut without failure, and again after 10 s;
 *  4. only then sends `commit` and announces "updated".
 *
 * Anything else (bad reply, deadline, helper death) leads to the rollback: the
 * helper reinstalls the previous version, the history goes back to the copy
 * and the previous daemon comes up again. If the helper dies without managing
 * to roll back, the supervisor calls `recover` (the same as the boot unit).
 *
 * The logic has no effect on its own: everything goes through the `Backend`,
 * which the test swaps for a fake. No wait blocks: each step is an
 * asynchronous reply.
 */
class UpdateSupervisor : public QObject
{
    Q_OBJECT
public:
    /// What the daemon's `health()` said.
    struct Health {
        bool reachable = false;
        bool ready = false;
        QString version;
        QString shortcut;
        /// The process `startDaemon` started has already exited: nothing left to wait for.
        bool exited = false;
    };

    /// The outside world.
    class Backend
    {
    public:
        virtual ~Backend() = default;
        /// `pkexec surr-update-helper` with @p args; lines and the end come
        /// back through `helperLine` and `helperFinished`.
        virtual void startHelper(const QStringList &args) = 0;
        virtual void writeToHelper(const QString &line) = 0;
        /// Asks the daemon to quit; the name vanishing comes back through
        /// `daemonGone` (right away, if it is not even running).
        virtual void askDaemonToQuit() = 0;
        /// Asks the daemon to stay (the deadline expired); reply through
        /// `daemonQuitCancelled`: true if it confirmed it stays.
        virtual void cancelDaemonQuit() = 0;
        virtual void startDaemon() = 0;
        /// Stops the daemon that `startDaemon` started and calls @p then when it has exited.
        virtual void stopStartedDaemon(std::function<void()> then) = 0;
        /// Reply through `healthAnswered`.
        virtual void queryHealth() = 0;
        /// `surr --version` and the engine selftest; reply through `filesChecked`.
        virtual void checkInstalledFiles(const QString &expectedVersion) = 0;
        /// Copies the history and writes the pending-transaction marker.
        virtual bool snapshotHistory() = 0;
        /// Puts the copy back, only if the new version migrated the database.
        virtual bool restoreHistory() = 0;
        /// `pkexec surr-update-helper recover`; reply through `recoverFinished`.
        virtual void runRecover() = 0;
        virtual void notify(const QString &title, const QString &text, bool error) = 0;
        virtual void finish(int exitCode) = 0;
    };

    /// Deadlines; the test shortens them.
    struct Timing {
        int quitWaitMs = 5 * 60 * 1000;   ///< the dictation in progress to finish
        int quitCancelGraceMs = 30 * 1000; ///< the daemon that was already quitting to vanish from the bus
        int healthPollMs = 500;
        int healthDeadlineMs = 60 * 1000; ///< the daemon to come up and answer
        int probationMs = 10 * 1000;      ///< standing after ready
        int commitWaitMs = 2 * 60 * 1000;
    };

    /// Exit codes of the supervisor.
    enum Exit : int { Updated = 0, NothingChanged = 2, Cancelled = 3, RolledBack = 4, Broken = 5 };

    explicit UpdateSupervisor(Backend *backend, QObject *parent = nullptr);
    ~UpdateSupervisor() override;

    void setTiming(const Timing &timing);
    void start(const QString &sourceDir, const QString &from, const QString &to);

    // Inputs the Backend delivers.
    void helperLine(const QString &line);
    void helperFinished(int exitCode);
    void daemonGone();
    void daemonQuitCancelled(bool stays);
    void healthAnswered(const Health &health);
    void filesChecked(bool ok, const QString &problem);
    void recoverFinished(int exitCode);

    /// The step in progress, as text (log and tests).
    QString step() const;

private:
    void proceedToInstall();
    void rollback(const QString &reason);
    void restartPrevious(int exitCode, const QString &title, const QString &text);
    void finishWith(int exitCode);
    void pollHealth();

    struct Private;
    Private *d;
};

/// `surr --update-apply <folder> --from <version> --to <version>`: builds the
/// real backend and runs the supervisor to the end. Returns the exit code.
int runUpdateSupervisor(QApplication &app, const QString &dir, const QString &from, const QString &to);

} // namespace surr
