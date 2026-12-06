#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>

#include <sys/types.h>

namespace surr::helper {

/// The helper's exit codes; the supervisor picks the message from them.
/// `pkexec` uses 126 (password dialog closed) and 127 (not authorized).
enum Exit : int {
    ExitDone = 0,           ///< updated and confirmed, or `recover` with nothing pending
    ExitUsage = 2,          ///< invalid request or precondition; nothing changed
    ExitCancelled = 3,      ///< cancelled before installing; nothing changed
    ExitRolledBack = 4,     ///< failed after starting and went back to the previous version
    ExitRollbackFailed = 5, ///< the rollback failed too: the journal stays for the boot
    ExitRecoveryFailed = 6, ///< an earlier transaction did not undo; nothing new starts
    ExitNotRoot = 10,
    /// Tests only: the process "died" at the marked point, undoing nothing.
    ExitSimulatedCrash = 99,
};

/// The system commands. Real in the helper, fake in the test.
class System
{
public:
    struct Result {
        int exitCode = -1;
        QByteArray out;
        QByteArray err;
        bool timedOut = false;
    };
    virtual ~System() = default;
    /// Runs @p program to the end or to the deadline, with no stdin and a minimal environment.
    virtual Result run(const QString &program, const QStringList &args, int timeoutMs) = 0;
};

/// The conversation with the supervisor: lines on stdout and stdin, which
/// pkexec relays. Real in the helper, fake in the test.
class Channel
{
public:
    virtual ~Channel() = default;
    virtual void send(const QString &line) = 0;
    /// The next line. Empty on end of file (the supervisor died) or on the deadline.
    virtual std::optional<QString> receive(int timeoutMs) = 0;
};

struct Config {
    /// Journal and copies of the transaction. In the package, `/var/lib/surr/atualizacao`.
    QString stateDir;
    QString keyring;
    QStringList trustedFingerprints;
    QString gpgv = QStringLiteral("/usr/bin/gpgv");
    QString aptGet = QStringLiteral("/usr/bin/apt-get");
    QString dpkg = QStringLiteral("/usr/bin/dpkg");
    QString dpkgQuery = QStringLiteral("/usr/bin/dpkg-query");
    QString dpkgDeb = QStringLiteral("/usr/bin/dpkg-deb");
    /// Wait for `install` and for `commit`. With no answer, it cancels or rolls back.
    int commandTimeoutMs = 10 * 60 * 1000;
};

struct ApplyRequest {
    /// The user's folder with novo.json(.sig), novo.deb, anterior.json(.sig) and
    /// anterior.deb, all owned by the user (`PKEXEC_UID`).
    QString sourceDir;
    QString from; ///< installed Debian version, which is the one to roll back to
    QString to;   ///< new Debian version
    uid_t owner = 0;
};

/**
 * An update of the surr package, all or nothing.
 *
 * Prepare (copy to root's folder, check signature, sum, fields and versions,
 * simulate apt) → `ready` → wait for `install` → install and check →
 * `installed` → wait for `commit` → confirm. Any failure after the install
 * starts, a `rollback`, the end of stdin or the deadline leads to the
 * rollback: the previous `.deb`, checked the same way, with
 * `--allow-downgrades`.
 *
 * Each step writes the state to the journal (`transacao.json`, by rename after
 * fsync) before touching the system: if the process dies or the power is cut,
 * `recover()` knows what to undo. It is what the boot unit calls.
 */
class Transaction
{
public:
    Transaction(Config config, System &system, Channel &channel);

    int apply(const ApplyRequest &request);
    /// Undoes a pending transaction, if there is one. Idempotent.
    int recover();

    /// Name of the journal inside `stateDir`.
    static QString journalName() { return QStringLiteral("transacao.json"); }

    /// Tests only: `apply` stops right after writing this state to the journal
    /// (or after the install fails, at "install-failed"), as if the process had
    /// died there. It is what proves that `recover` undoes each case.
    void setCrashPointForTesting(const QString &stage) { m_crashPoint = stage; }

private:
    bool crashHere(const QString &stage) const { return !m_crashPoint.isEmpty() && m_crashPoint == stage; }
    int recoverLocked();
    bool prepareStateDir(QString *error);
    std::optional<QJsonObject> readJournal(QString *error) const;
    bool writeJournal(const QJsonObject &journal, QString *error);
    void removeJournalAndDir(const QString &dir);
    bool copyFromUser(const QString &source, const QString &dest, qint64 maxBytes, uid_t owner, QString *error);
    bool verifyPair(const QString &dir, const QString &prefix, const QString &expectedVersion, QString *error);
    QString installedVersion(QString *status = nullptr);
    QString architecture();
    bool installAndCheck(const QString &deb, const QString &expectedVersion, bool downgrade, QString *error);
    /// The rollback .deb is the one that was checked: journal sum and package fields.
    bool verifyRollbackPackage(const QJsonObject &journal, QString *error);
    /// Rolls back to @p from with the `anterior.deb` in @p dir. Keeps the journal if it fails.
    bool rollback(QJsonObject journal, const QString &reason, QString *error);
    int failBeforeInstall(const QString &dir, const QString &code, const QString &message);
    void log(const QString &message) const;

    Config m_config;
    System &m_system;
    Channel &m_channel;
    QString m_crashPoint;
};

} // namespace surr::helper
