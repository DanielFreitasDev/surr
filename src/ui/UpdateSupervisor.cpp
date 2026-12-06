#include "UpdateSupervisor.h"

#include "EnginePaths.h"
#include "HistoryStore.h"
#include "Notifications.h"
#include "UpdateManager.h"
#include "ReleaseManifest.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <KLocalizedString>
#include <KNotification>

#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>

#include <cerrno>
#include <csignal>

#include <sys/types.h>

namespace surr {

namespace {

const QString kDaemonService = QStringLiteral("br.com.cepify.Surr");
const QString kSupervisorService = QStringLiteral("br.com.cepify.Surr.Updater");
const QString kPkexec = QStringLiteral("/usr/bin/pkexec");

/// The helper's error code, as a sentence for the notification.
QString helperProblem(const QString &code, const QString &detail)
{
    if (code == QLatin1String("signature")) {
        return i18n("The signature of the new version does not match.");
    }
    if (code == QLatin1String("package")) {
        return i18n("The downloaded package is not the one that was published.");
    }
    if (code == QLatin1String("manifest")) {
        return i18n("The manifest of the new version does not match.");
    }
    if (code == QLatin1String("source")) {
        return i18n("The downloaded files could not be read.");
    }
    if (code == QLatin1String("simulate")) {
        return i18n("The system cannot install the new version right now (dependencies).");
    }
    if (code == QLatin1String("not-installed")) {
        return i18n("The installed version changed since the check.");
    }
    if (code == QLatin1String("busy")) {
        return i18n("Another Surr update is in progress.");
    }
    if (code == QLatin1String("recovery-failed")) {
        return i18n("A previous update has not been undone yet; restart the computer and try again.");
    }
    if (code.isEmpty()) {
        return i18n("The update could not start.");
    }
    return i18n("The update failed (%1).", detail.isEmpty() ? code : code + QStringLiteral(": ") + detail);
}

} // namespace

struct UpdateSupervisor::Private {
    enum class Step {
        Idle,
        Authorizing, ///< pkexec and the helper's preparation
        WaitingOld,  ///< the current daemon quitting
        Cancelling,
        Installing,
        CheckingFiles,
        StartingNew,
        Probation,
        Committing,
        RollingBack,
        Recovering,
        Restarting, ///< the previous daemon coming up again
        Done,
    };
    Backend *backend = nullptr;
    Timing timing;
    Step step = Step::Idle;
    QString dir;
    QString from;
    QString to;
    QString errorCode;
    QString errorDetail;
    QString rollbackReason;
    QString cancelReason;
    bool daemonGoneSeen = false;
    bool newDaemonStarted = false;
    int pendingExit = 0;
    QString pendingTitle;
    QString pendingText;
    QElapsedTimer clock;
    QTimer *quitTimer = nullptr;
    QTimer *graceTimer = nullptr;
    QTimer *pollTimer = nullptr;
    QTimer *probationTimer = nullptr;
    QTimer *commitTimer = nullptr;

    QString newVersion() const { return ReleaseFormat::upstreamVersion(to); }
    QString oldVersion() const { return ReleaseFormat::upstreamVersion(from); }
};

UpdateSupervisor::UpdateSupervisor(Backend *backend, QObject *parent)
    : QObject(parent)
    , d(new Private)
{
    d->backend = backend;
    auto makeTimer = [this] {
        auto *t = new QTimer(this);
        t->setSingleShot(true);
        return t;
    };
    d->quitTimer = makeTimer();
    d->graceTimer = makeTimer();
    d->pollTimer = makeTimer();
    d->probationTimer = makeTimer();
    d->commitTimer = makeTimer();

    connect(d->quitTimer, &QTimer::timeout, this, [this] {
        if (d->step != Private::Step::WaitingOld) {
            return;
        }
        // The dictation did not finish in time. Before canceling, the daemon
        // has to confirm that it stays: with the quit request standing, it
        // would quit at the end of the dictation with nobody to bring it back
        // up (found in the review).
        qCInfo(SURR_APP) << "supervisor: the daemon did not quit in time; asking it to stay";
        d->backend->cancelDaemonQuit();
    });
    connect(d->graceTimer, &QTimer::timeout, this, [this] {
        if (d->step != Private::Step::WaitingOld) {
            return;
        }
        // It said it does not stay, but it did not quit either: nothing was
        // installed; the mark of whoever vanishes later is daemonGone, in the
        // cancellation.
        d->cancelReason = i18n("Surr did not respond to the restart request.");
        d->step = Private::Step::Cancelling;
        d->backend->writeToHelper(QStringLiteral("cancel"));
    });
    connect(d->pollTimer, &QTimer::timeout, this, &UpdateSupervisor::pollHealth);
    connect(d->probationTimer, &QTimer::timeout, this, [this] {
        if (d->step == Private::Step::Probation) {
            d->backend->queryHealth();
        }
    });
    connect(d->commitTimer, &QTimer::timeout, this, [this] {
        if (d->step != Private::Step::Committing) {
            return;
        }
        // The confirmation takes milliseconds. If the helper hung after
        // "commit", the new version is already up and checked; the journal, if
        // it was left behind, is resolved by the boot unit.
        // Without the helper's confirmation, "updated" would be a promise: the
        // journal may have stayed at "installed", and the boot would roll back
        // silently.
        qCWarning(SURR_APP) << "supervisor: the helper did not finish the confirmation";
        d->backend->notify(i18n("Update without final confirmation"),
                           i18n("Version %1 is running, but the installer did not confirm the end. If the "
                                "computer restarts before you update again, it goes back to version %2.",
                                d->newVersion(), d->oldVersion()),
                           true);
        finishWith(Broken);
    });
}

UpdateSupervisor::~UpdateSupervisor() { delete d; }

void UpdateSupervisor::setTiming(const Timing &timing) { d->timing = timing; }

QString UpdateSupervisor::step() const
{
    switch (d->step) {
    case Private::Step::Idle:
        return QStringLiteral("idle");
    case Private::Step::Authorizing:
        return QStringLiteral("authorizing");
    case Private::Step::WaitingOld:
        return QStringLiteral("waiting-old");
    case Private::Step::Cancelling:
        return QStringLiteral("cancelling");
    case Private::Step::Installing:
        return QStringLiteral("installing");
    case Private::Step::CheckingFiles:
        return QStringLiteral("checking-files");
    case Private::Step::StartingNew:
        return QStringLiteral("starting-new");
    case Private::Step::Probation:
        return QStringLiteral("probation");
    case Private::Step::Committing:
        return QStringLiteral("committing");
    case Private::Step::RollingBack:
        return QStringLiteral("rolling-back");
    case Private::Step::Recovering:
        return QStringLiteral("recovering");
    case Private::Step::Restarting:
        return QStringLiteral("restarting");
    case Private::Step::Done:
        return QStringLiteral("done");
    }
    return {};
}

void UpdateSupervisor::start(const QString &sourceDir, const QString &from, const QString &to)
{
    d->dir = sourceDir;
    d->from = from;
    d->to = to;
    d->step = Private::Step::Authorizing;
    qCInfo(SURR_APP) << "supervisor: updating from" << from << "to" << to;
    d->backend->notify(i18n("Updating Surr"),
                       i18n("Version %1. Confirm with the administrator password; Surr restarts by itself at the end.",
                            d->newVersion()),
                       false);
    d->backend->startHelper({QStringLiteral("apply"), QStringLiteral("--source"), sourceDir, QStringLiteral("--from"), from,
                             QStringLiteral("--to"), to});
}

void UpdateSupervisor::helperLine(const QString &line)
{
    qCInfo(SURR_APP) << "helper:" << line;
    if (line == QLatin1String("ready")) {
        if (d->step == Private::Step::Authorizing) {
            // Everything checked on the root side. Only now does the current daemon quit.
            d->step = Private::Step::WaitingOld;
            d->quitTimer->start(d->timing.quitWaitMs);
            d->backend->askDaemonToQuit();
        }
    } else if (line.startsWith(QLatin1String("installed "))) {
        if (d->step == Private::Step::Installing) {
            d->step = Private::Step::CheckingFiles;
            d->backend->checkInstalledFiles(d->newVersion());
        }
    } else if (line.startsWith(QLatin1String("error "))) {
        d->errorCode = line.section(QLatin1Char(' '), 1, 1);
        d->errorDetail = line.section(QLatin1Char(' '), 2);
    }
    // "stage …" and "done …" stay only in the log: the end is decided by the exit code.
}

void UpdateSupervisor::daemonGone()
{
    d->daemonGoneSeen = true;
    if (d->step == Private::Step::WaitingOld) {
        d->quitTimer->stop();
        d->graceTimer->stop();
        proceedToInstall();
    }
}

void UpdateSupervisor::daemonQuitCancelled(bool stays)
{
    if (d->step != Private::Step::WaitingOld) {
        return;
    }
    if (stays) {
        // It confirmed that it stays: nothing was installed, and it is left for later.
        d->cancelReason = i18n("The dictation in progress did not finish in time; try again later.");
        d->step = Private::Step::Cancelling;
        d->backend->writeToHelper(QStringLiteral("cancel"));
        return;
    }
    // It was already quitting (or has quit): the update proceeds when the name vanishes.
    d->graceTimer->start(d->timing.quitCancelGraceMs);
}

void UpdateSupervisor::proceedToInstall()
{
    if (!d->backend->snapshotHistory()) {
        // Without the copy, the rollback would not guarantee the history: do not install.
        d->cancelReason = i18n("Could not copy the history before installing.");
        d->step = Private::Step::Cancelling;
        d->backend->writeToHelper(QStringLiteral("cancel"));
        return;
    }
    d->step = Private::Step::Installing;
    d->backend->writeToHelper(QStringLiteral("install"));
}

void UpdateSupervisor::filesChecked(bool ok, const QString &problem)
{
    if (d->step != Private::Step::CheckingFiles) {
        return;
    }
    if (!ok) {
        rollback(problem);
        return;
    }
    d->step = Private::Step::StartingNew;
    d->newDaemonStarted = true;
    d->backend->startDaemon();
    d->clock.start();
    d->pollTimer->start(d->timing.healthPollMs);
}

void UpdateSupervisor::pollHealth()
{
    if (d->step == Private::Step::StartingNew || d->step == Private::Step::Restarting) {
        d->backend->queryHealth();
    }
}

void UpdateSupervisor::healthAnswered(const Health &h)
{
    const bool good = h.reachable && h.ready && h.version == d->newVersion() && h.shortcut != QLatin1String("failed");
    switch (d->step) {
    case Private::Step::StartingNew:
        if (good) {
            // Ready; now it has to stay up.
            d->step = Private::Step::Probation;
            d->probationTimer->start(d->timing.probationMs);
        } else if (h.reachable && h.ready && h.shortcut == QLatin1String("failed")) {
            rollback(i18n("The new Surr's shortcut was not registered."));
        } else if (h.reachable && h.ready && h.version != d->newVersion()) {
            rollback(i18n("The Surr that came up says it is version %1.", h.version));
        } else if (!h.reachable && h.exited) {
            // The process that came up has already exited: waiting for the
            // deadline would only leave the user a minute without dictation. In
            // the human test (2026-12-03), the deliberately broken 0.8.95 died
            // in milliseconds and the rollback waited the full 60 s.
            rollback(i18n("The new Surr closed right after opening."));
        } else if (d->clock.elapsed() >= d->timing.healthDeadlineMs) {
            rollback(i18n("The new Surr did not respond in time."));
        } else {
            d->pollTimer->start(d->timing.healthPollMs);
        }
        return;
    case Private::Step::Probation:
        if (good) {
            d->step = Private::Step::Committing;
            d->commitTimer->start(d->timing.commitWaitMs);
            d->backend->writeToHelper(QStringLiteral("commit"));
        } else {
            rollback(i18n("The new Surr stopped in the first few seconds."));
        }
        return;
    case Private::Step::Restarting:
        // A previous one that closed right after opening has nothing to wait for either.
        if ((h.reachable && h.ready) || h.exited || d->clock.elapsed() >= d->timing.healthDeadlineMs) {
            QString text = d->pendingText;
            if (!(h.reachable && h.ready)) {
                text = i18n("%1 If Surr does not appear in the tray, open it from the menu.", text);
            }
            d->backend->notify(d->pendingTitle, text, true);
            finishWith(d->pendingExit);
        } else {
            d->pollTimer->start(d->timing.healthPollMs);
        }
        return;
    default:
        return;
    }
}

void UpdateSupervisor::rollback(const QString &reason)
{
    qCWarning(SURR_APP) << "supervisor: going back to the previous version:" << reason;
    d->rollbackReason = reason;
    d->pollTimer->stop();
    d->probationTimer->stop();
    d->commitTimer->stop();
    d->step = Private::Step::RollingBack;
    auto send = [this] { d->backend->writeToHelper(QStringLiteral("rollback")); };
    // The new daemon quits before its files are swapped.
    if (d->newDaemonStarted) {
        d->newDaemonStarted = false;
        d->backend->stopStartedDaemon(send);
    } else {
        send();
    }
}

void UpdateSupervisor::restartPrevious(int exitCode, const QString &title, const QString &text)
{
    d->pendingExit = exitCode;
    d->pendingTitle = title;
    d->pendingText = text;
    d->step = Private::Step::Restarting;
    d->backend->startDaemon();
    d->clock.restart();
    d->pollTimer->start(d->timing.healthPollMs);
}

void UpdateSupervisor::helperFinished(int exitCode)
{
    qCInfo(SURR_APP) << "supervisor: the helper exited with" << exitCode << "at step" << step();
    auto rolledBack = [this] {
        // Data as it was when the previous daemon quit.
        d->backend->restoreHistory();
        const QString reason = !d->rollbackReason.isEmpty() ? d->rollbackReason
            : d->errorCode.isEmpty()                         ? i18n("The installation of the new version failed.")
                                                             : helperProblem(d->errorCode, d->errorDetail);
        restartPrevious(RolledBack, i18n("The update did not work"),
                        i18n("%1 Surr went back to version %2.", reason, d->oldVersion()));
    };
    auto broken = [this] {
        d->backend->notify(i18n("The update was left half done"),
                           i18n("The computer goes back to version %1 by itself on the next boot. If Surr "
                                "does not work until then, restart the computer.",
                                d->oldVersion()),
                           true);
        d->backend->startDaemon();
        finishWith(Broken);
    };
    auto recover = [this] {
        d->step = Private::Step::Recovering;
        d->backend->runRecover();
    };

    switch (d->step) {
    case Private::Step::Authorizing:
        // Nothing changed, and the current daemon never quit.
        if (exitCode == 126 || exitCode == 127) {
            d->backend->notify(i18n("Update canceled"),
                               i18n("The administrator password was not confirmed. Surr stays on version %1.",
                                    d->oldVersion()),
                               false);
            finishWith(Cancelled);
        } else {
            d->backend->notify(i18n("The update did not start"),
                               i18n("%1 Surr stays on version %2.", helperProblem(d->errorCode, d->errorDetail),
                                    d->oldVersion()),
                               true);
            finishWith(NothingChanged);
        }
        return;
    case Private::Step::WaitingOld:
    case Private::Step::Cancelling: {
        d->quitTimer->stop();
        const QString text = i18n("%1 Surr stays on version %2.",
                                  d->cancelReason.isEmpty() ? helperProblem(d->errorCode, d->errorDetail)
                                                            : d->cancelReason,
                                  d->oldVersion());
        if (d->daemonGoneSeen) {
            // The daemon had already quit: nothing was installed, it just comes up again.
            restartPrevious(Cancelled, i18n("Update postponed"), text);
        } else {
            d->backend->notify(i18n("Update postponed"), text, false);
            finishWith(Cancelled);
        }
        return;
    }
    case Private::Step::Installing:
    case Private::Step::RollingBack:
        if (exitCode == 4) {
            rolledBack();
        } else if (exitCode == 5) {
            broken();
        } else {
            recover(); // died without undoing: recover undoes it now
        }
        return;
    case Private::Step::CheckingFiles:
    case Private::Step::StartingNew:
    case Private::Step::Probation:
        // The helper died before the confirmation: nobody is holding the rollback.
        d->pollTimer->stop();
        d->probationTimer->stop();
        d->rollbackReason = i18n("The installer stopped before confirming the new version.");
        if (d->newDaemonStarted) {
            d->newDaemonStarted = false;
            d->backend->stopStartedDaemon(recover);
        } else {
            recover();
        }
        return;
    case Private::Step::Committing:
        d->commitTimer->stop();
        if (exitCode == 0) {
            qCInfo(SURR_APP) << "supervisor: updated to" << d->to;
            d->backend->notify(i18n("Surr updated"), i18n("You are now on version %1.", d->newVersion()), false);
            finishWith(Updated);
            return;
        }
        // It did not confirm: the new daemon quits and the rollback follows the usual path.
        d->rollbackReason = i18n("The confirmation of the new version failed.");
        d->newDaemonStarted = false;
        d->backend->stopStartedDaemon([this, exitCode, rolledBack, broken, recover] {
            if (exitCode == 4) {
                rolledBack();
            } else if (exitCode == 5) {
                broken();
            } else {
                recover();
            }
        });
        return;
    default:
        return;
    }
}

void UpdateSupervisor::recoverFinished(int exitCode)
{
    if (d->step != Private::Step::Recovering) {
        return;
    }
    if (exitCode == 0) {
        d->backend->restoreHistory();
        const QString reason =
            d->rollbackReason.isEmpty() ? i18n("The installation of the new version failed.") : d->rollbackReason;
        restartPrevious(RolledBack, i18n("The update did not work"),
                        i18n("%1 Surr went back to version %2.", reason, d->oldVersion()));
        return;
    }
    d->backend->notify(i18n("The update was left half done"),
                       i18n("The computer goes back to version %1 by itself on the next boot. If Surr "
                            "does not work until then, restart the computer.",
                            d->oldVersion()),
                       true);
    d->backend->startDaemon();
    finishWith(Broken);
}

void UpdateSupervisor::finishWith(int exitCode)
{
    d->step = Private::Step::Done;
    d->quitTimer->stop();
    d->graceTimer->stop();
    d->pollTimer->stop();
    d->probationTimer->stop();
    d->commitTimer->stop();
    d->backend->finish(exitCode);
}

// ---------------------------------------------------------------------------
// The real backend.
// ---------------------------------------------------------------------------

namespace {

class RealBackend : public QObject, public UpdateSupervisor::Backend
{
public:
    RealBackend(const QString &dir, const QString &from, const QString &to)
        : m_dir(dir)
        , m_from(from)
        , m_to(to)
    {
    }
    void setSupervisor(UpdateSupervisor *supervisor) { m_supervisor = supervisor; }

    void startHelper(const QStringList &args) override
    {
        m_helper = new QProcess(this);
        m_helper->setProgram(kPkexec);
        m_helper->setArguments(QStringList{QStringLiteral(SURR_UPDATE_HELPER_INSTALLED)} + args);
        connect(m_helper, &QProcess::readyReadStandardOutput, this, [this] {
            m_buffer += m_helper->readAllStandardOutput();
            deliverLines();
        });
        connect(m_helper, &QProcess::readyReadStandardError, this, [this] {
            for (const QByteArray &line : m_helper->readAllStandardError().split('\n')) {
                if (!line.trimmed().isEmpty()) {
                    qCInfo(SURR_APP) << "helper:" << QString::fromUtf8(line.trimmed());
                }
            }
        });
        connect(m_helper, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
            m_buffer += m_helper->readAllStandardOutput();
            if (!m_buffer.isEmpty() && !m_buffer.endsWith('\n')) {
                m_buffer += '\n';
            }
            deliverLines();
            m_supervisor->helperFinished(status == QProcess::NormalExit ? exitCode : -1);
        });
        connect(m_helper, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                m_supervisor->helperFinished(127);
            }
        });
        m_helper->start();
    }

    void writeToHelper(const QString &line) override
    {
        if (m_helper && m_helper->state() == QProcess::Running) {
            m_helper->write(line.toUtf8() + '\n');
        }
    }

    void askDaemonToQuit() override
    {
        // The watcher is born before the request: the name vanishing cannot slip by.
        auto *watcher = new QDBusServiceWatcher(kDaemonService, QDBusConnection::sessionBus(),
                                                QDBusServiceWatcher::WatchForUnregistration, this);
        connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { m_supervisor->daemonGone(); });
        QDBusMessage call = QDBusMessage::createMethodCall(kDaemonService, QStringLiteral("/Control"),
                                                           QStringLiteral("br.com.cepify.Surr.Control"),
                                                           QStringLiteral("quitForUpdate"));
        call.setAutoStartService(false);
        auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusMessage reply = w->reply();
            if (reply.type() == QDBusMessage::ErrorMessage) {
                const QString name = reply.errorName();
                // No daemon running: nothing to wait for.
                if (name == QLatin1String("org.freedesktop.DBus.Error.ServiceUnknown")
                    || name == QLatin1String("org.freedesktop.DBus.Error.NameHasNoOwner")) {
                    m_supervisor->daemonGone();
                } else {
                    // Another error: the wait deadline cancels the update.
                    qCWarning(SURR_APP) << "supervisor: the daemon refused the quit request:" << name;
                }
            }
        });
    }

    void cancelDaemonQuit() override
    {
        QDBusMessage call = QDBusMessage::createMethodCall(kDaemonService, QStringLiteral("/Control"),
                                                           QStringLiteral("br.com.cepify.Surr.Control"),
                                                           QStringLiteral("cancelQuitForUpdate"));
        call.setAutoStartService(false);
        auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusPendingReply<bool> reply = *w;
            m_supervisor->daemonQuitCancelled(!reply.isError() && reply.value());
        });
    }

    void startDaemon() override
    {
        // The package's executable, by path: after installing or rolling back,
        // it is whatever version is there.
        qint64 pid = 0;
        if (QProcess::startDetached(QStringLiteral(SURR_UPDATE_PACKAGED_BINARY), {}, QString(), &pid)) {
            m_daemonPid = pid;
        } else {
            qCWarning(SURR_APP) << "supervisor: the daemon could not be started";
        }
    }

    void stopStartedDaemon(std::function<void()> then) override
    {
        const qint64 pid = m_daemonPid;
        m_daemonPid = 0;
        if (pid <= 0) {
            then();
            return;
        }
        ::kill(pid_t(pid), SIGTERM);
        auto *clock = new QElapsedTimer;
        clock->start();
        auto *timer = new QTimer(this);
        timer->setInterval(100);
        connect(timer, &QTimer::timeout, this, [timer, clock, pid, then] {
            const bool gone = ::kill(pid_t(pid), 0) != 0 && errno == ESRCH;
            if (!gone && clock->elapsed() < 3000) {
                return;
            }
            if (!gone) {
                ::kill(pid_t(pid), SIGKILL);
            }
            timer->stop();
            timer->deleteLater();
            delete clock;
            then();
        });
        timer->start();
    }

    void queryHealth() override
    {
        QDBusMessage call = QDBusMessage::createMethodCall(kDaemonService, QStringLiteral("/Control"),
                                                           QStringLiteral("br.com.cepify.Surr.Control"),
                                                           QStringLiteral("health"));
        call.setAutoStartService(false);
        auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 2000), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            UpdateSupervisor::Health h;
            // The daemon we started is not our child (startDetached hands it
            // to init), so the question is whether the PID still exists.
            h.exited = m_daemonPid > 0 && ::kill(pid_t(m_daemonPid), 0) != 0 && errno == ESRCH;
            const QDBusPendingReply<QString> reply = *w;
            if (!reply.isError()) {
                const QJsonObject o = QJsonDocument::fromJson(reply.value().toUtf8()).object();
                h.reachable = true;
                h.ready = o.value(QLatin1String("ready")).toBool();
                h.version = o.value(QLatin1String("version")).toString();
                h.shortcut = o.value(QLatin1String("shortcut")).toString();
            }
            m_supervisor->healthAnswered(h);
        });
    }

    void checkInstalledFiles(const QString &expectedVersion) override
    {
        // 1. The installed binary reports the new version (without touching the compositor).
        auto *version = new QProcess(this);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        version->setProcessEnvironment(env);
        connect(version, &QProcess::finished, this, [this, version, expectedVersion](int code, QProcess::ExitStatus st) {
            version->deleteLater();
            const QString said = QString::fromUtf8(version->readAllStandardOutput()).trimmed();
            if (st != QProcess::NormalExit || code != 0 || said != QStringLiteral("Surr ") + expectedVersion) {
                m_supervisor->filesChecked(false, i18n("The installed Surr does not report version %1 (\"%2\").",
                                                       expectedVersion, said));
                return;
            }
            // 2. The installed engine separates speech from silence using the package's clip.
            auto *engine = new QProcess(this);
            connect(engine, &QProcess::finished, this, [this, engine](int code, QProcess::ExitStatus st) {
                engine->deleteLater();
                const bool ok = st == QProcess::NormalExit && code == 0;
                m_supervisor->filesChecked(ok, ok ? QString() : i18n("The new version's engine selftest failed."));
            });
            connect(engine, &QProcess::errorOccurred, this, [this, engine](QProcess::ProcessError e) {
                if (e == QProcess::FailedToStart) {
                    engine->deleteLater();
                    m_supervisor->filesChecked(false, i18n("The new version's engine could not be run."));
                }
            });
            QTimer::singleShot(90'000, engine, [engine] { engine->kill(); });
            engine->start(EnginePaths::engine(), {QStringLiteral("--accelerator"), QStringLiteral("cpu"),
                                                   QStringLiteral("--selftest"), EnginePaths::sampleClip()});
        });
        connect(version, &QProcess::errorOccurred, this, [this, version](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) {
                version->deleteLater();
                m_supervisor->filesChecked(false, i18n("The installed Surr could not be run."));
            }
        });
        QTimer::singleShot(20'000, version, [version] { version->kill(); });
        version->start(QStringLiteral(SURR_UPDATE_PACKAGED_BINARY), {QStringLiteral("--version")});
    }

    bool snapshotHistory() override
    {
        const QString from = HistoryStore::defaultDirectory();
        const QString to = m_dir + QStringLiteral("/historico");
        QDir(to).removeRecursively();
        if (!QDir().mkpath(to)) {
            return false;
        }
        for (const QString &name : historyFiles()) {
            const QString source = from + QLatin1Char('/') + name;
            if (QFileInfo::exists(source) && !QFile::copy(source, to + QLatin1Char('/') + name)) {
                return false;
            }
        }
        // The pending-transaction marker: if everything stops from here on
        // (the boot undoes the installation), the daemon that comes up later
        // puts the history back and notifies. The PID tells the new daemon that
        // the swap is still in progress.
        const QJsonObject marker{{QStringLiteral("from"), m_from},
                                 {QStringLiteral("to"), m_to},
                                 {QStringLiteral("snapshot"), to},
                                 {QStringLiteral("supervisorPid"), QCoreApplication::applicationPid()}};
        QFile file(UpdateManager::pendingMarkerPath());
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)
            || file.write(QJsonDocument(marker).toJson(QJsonDocument::Compact)) < 0) {
            return false;
        }
        m_snapshot = true;
        return true;
    }

    bool restoreHistory() override
    {
        if (!m_snapshot) {
            return true;
        }
        // Only if the new version migrated the database: the previous one
        // would open it read-only (HistoryStore::open). Without a migration,
        // what was dictated in the new version before the rollback stays (D9
        // of the plan; found in the review).
        const QString db = HistoryStore::defaultDirectory() + QLatin1Char('/') + HistoryStore::databaseFileName();
        if (HistoryStore::schemaVersionAt(db) <= HistoryStore::kSchemaVersion) {
            return true;
        }
        const bool ok = UpdateManager::restoreHistorySnapshot(m_dir + QStringLiteral("/historico"));
        qCInfo(SURR_APP) << "supervisor: the migrated history went back to the pre-swap copy:" << ok;
        return ok;
    }

    void runRecover() override
    {
        auto *recover = new QProcess(this);
        connect(recover, &QProcess::finished, this, [this, recover](int code, QProcess::ExitStatus st) {
            recover->deleteLater();
            m_supervisor->recoverFinished(st == QProcess::NormalExit ? code : -1);
        });
        connect(recover, &QProcess::errorOccurred, this, [this, recover](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) {
                recover->deleteLater();
                m_supervisor->recoverFinished(127);
            }
        });
        recover->start(kPkexec, {QStringLiteral(SURR_UPDATE_HELPER_INSTALLED), QStringLiteral("recover")});
    }

    void notify(const QString &title, const QString &text, bool error) override
    {
        auto *n = newNotification(error ? NotificationEvent::Error : NotificationEvent::Notice);
        n->setTitle(title);
        n->setText(text);
        n->setIconName(error ? QStringLiteral("dialog-error") : QStringLiteral("system-software-update"));
        n->sendEvent();
    }

    void finish(int exitCode) override
    {
        // The update folder (the .deb files and the history copy, which holds
        // dictated text) and the marker are removed, except when the rollback
        // was left half done: then the daemon that comes up after the boot
        // still needs them.
        if (exitCode != UpdateSupervisor::Broken) {
            QFile::remove(UpdateManager::pendingMarkerPath());
            if (QFileInfo(m_dir).path() == UpdateManager::cacheRoot()) {
                QDir(m_dir).removeRecursively();
            }
        }
        // The notification goes over D-Bus asynchronously: exiting right away
        // would discard it (docs/learning/gotcha-dbus-assincrono-morre-na-saida.md).
        QTimer::singleShot(2000, qApp, [exitCode] { QCoreApplication::exit(exitCode); });
    }

private:
    static QStringList historyFiles()
    {
        return {QStringLiteral("history.sqlite3"), QStringLiteral("history.sqlite3-wal"),
                QStringLiteral("history.sqlite3-shm")};
    }

    void deliverLines()
    {
        for (qsizetype newline = m_buffer.indexOf('\n'); newline >= 0; newline = m_buffer.indexOf('\n')) {
            const QString line = QString::fromUtf8(m_buffer.left(newline)).trimmed();
            m_buffer.remove(0, newline + 1);
            if (!line.isEmpty()) {
                m_supervisor->helperLine(line);
            }
        }
    }

    UpdateSupervisor *m_supervisor = nullptr;
    QString m_dir;
    QString m_from;
    QString m_to;
    QPointer<QProcess> m_helper;
    QByteArray m_buffer;
    qint64 m_daemonPid = 0;
    bool m_snapshot = false;
};

} // namespace

int runUpdateSupervisor(QApplication &app, const QString &dir, const QString &from, const QString &to)
{
    // One supervisor at a time: the name on the bus is the lock.
    if (!QDBusConnection::sessionBus().registerService(kSupervisorService)) {
        qCWarning(SURR_APP) << "supervisor: an update is already in progress";
        return UpdateSupervisor::Cancelled;
    }
    if (!ReleaseFormat::isValidVersion(from) || !ReleaseFormat::isValidVersion(to) || !QDir::isAbsolutePath(dir)) {
        qCWarning(SURR_APP) << "supervisor: invalid request";
        return UpdateSupervisor::NothingChanged;
    }
    RealBackend backend(dir, from, to);
    UpdateSupervisor supervisor(&backend);
    backend.setSupervisor(&supervisor);
    supervisor.start(dir, from, to);
    return app.exec();
}

} // namespace surr
