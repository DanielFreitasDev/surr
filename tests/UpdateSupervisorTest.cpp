#include "UpdateSupervisor.h"

#include <QTest>

#include <memory>

using namespace surr;

// A failure in a QVERIFY/QCOMPARE inside a helper function only leaves THAT
// function; the test kept going. In a loop waiting for the "rollback", that
// spun forever and the log filled /tmp (7.4 GB on 2026-12-03). Each helper
// step leaves the test as well when it fails.
#define SURR_STEP(call)                                                                                                \
    do {                                                                                                               \
        call;                                                                                                          \
        if (QTest::currentTestFailed()) {                                                                              \
            return;                                                                                                    \
        }                                                                                                              \
    } while (false)

namespace {

using Health = UpdateSupervisor::Health;

/// The outside world, in memory: records each action, and the test answers.
class FakeBackend : public UpdateSupervisor::Backend
{
public:
    QStringList actions;
    QString lastText;
    bool snapshotOk = true;
    bool healthPending = false;
    int exitCode = -1;

    void startHelper(const QStringList &args) override { actions << QStringLiteral("helper ") + args.join(QLatin1Char(' ')); }
    void writeToHelper(const QString &line) override { actions << QStringLiteral("write ") + line; }
    void askDaemonToQuit() override { actions << QStringLiteral("quit"); }
    void cancelDaemonQuit() override { actions << QStringLiteral("cancel-quit"); }
    void startDaemon() override { actions << QStringLiteral("start-daemon"); }
    void stopStartedDaemon(std::function<void()> then) override
    {
        actions << QStringLiteral("stop-daemon");
        then();
    }
    void queryHealth() override
    {
        actions << QStringLiteral("health");
        healthPending = true;
    }
    void checkInstalledFiles(const QString &version) override { actions << QStringLiteral("check ") + version; }
    bool snapshotHistory() override
    {
        actions << QStringLiteral("snapshot");
        return snapshotOk;
    }
    bool restoreHistory() override
    {
        actions << QStringLiteral("restore");
        return true;
    }
    void runRecover() override { actions << QStringLiteral("recover"); }
    void notify(const QString &title, const QString &text, bool error) override
    {
        actions << (error ? QStringLiteral("notify-error ") : QStringLiteral("notify ")) + title;
        lastText = text;
    }
    void finish(int code) override
    {
        actions << QStringLiteral("finish ") + QString::number(code);
        exitCode = code;
    }
};

Health good(const QString &version = QStringLiteral("0.9.1"))
{
    return {true, true, version, QStringLiteral("bound")};
}

} // namespace

/**
 * The update supervisor: the order of things and the decision to confirm or
 * go back. No pkexec, no D-Bus and no process at all: the fake backend
 * records the actions and the test plays the helper and the daemons.
 */
class UpdateSupervisorTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void updatesAndConfirms();
    void passwordDismissedChangesNothing();
    void helperRefusalChangesNothing();
    void installFailureBringsThePreviousBack();
    void badFilesRollBack();
    void newDaemonThatNeverAnswersRollsBack();
    void newDaemonThatExitsAtOnceRollsBackAtOnce();
    void previousDaemonThatExitsAtOnceIsReported();
    void failedShortcutRollsBack();
    void wrongVersionRollsBack();
    void newDaemonThatDiesInProbationRollsBack();
    void busyDaemonPostponesTheUpdate();
    void daemonThatQuitsLateIsStartedAgain();
    void daemonAlreadyLeavingLetsTheUpdateProceed();
    void daemonThatNeitherStaysNorLeavesIsCancelled();
    void unconfirmedCommitIsNotAnnouncedAsUpdated();
    void noHistorySnapshotNoInstall();
    void helperDeathIsRecoveredRightAway();
    void failedRollbackIsReported();
    void failedRecoverIsReported();
    void failedCommitRollsBack();

private:
    /// From the start to the "install": the password, the ready, the current daemon leaving.
    void runUntilInstallSent();
    /// And up to the "installed", with the files check requested.
    void runUntilInstalled();
    /// From the "installed" to the new daemon up (before the 10 s probation).
    void runUntilNewDaemonStarts();
    void answerHealth(const Health &h);
    void bringPreviousBack(int expectedExit);

    std::unique_ptr<FakeBackend> m_fake;
    std::unique_ptr<UpdateSupervisor> m_supervisor;
};

void UpdateSupervisorTest::init()
{
    m_fake = std::make_unique<FakeBackend>();
    m_supervisor = std::make_unique<UpdateSupervisor>(m_fake.get());
    UpdateSupervisor::Timing timing;
    timing.quitWaitMs = 200;
    timing.quitCancelGraceMs = 200;
    timing.healthPollMs = 5;
    timing.healthDeadlineMs = 300;
    timing.probationMs = 30;
    timing.commitWaitMs = 1000;
    m_supervisor->setTiming(timing);
}

void UpdateSupervisorTest::cleanup()
{
    m_supervisor.reset();
    m_fake.reset();
}

void UpdateSupervisorTest::answerHealth(const Health &h)
{
    QTRY_VERIFY_WITH_TIMEOUT(m_fake->healthPending, 2000);
    m_fake->healthPending = false;
    m_supervisor->healthAnswered(h);
}

void UpdateSupervisorTest::runUntilInstallSent()
{
    m_supervisor->start(QStringLiteral("/var/tmp/surr-test/atualizacao/0.9.1"), QStringLiteral("0.9.0-1"),
                        QStringLiteral("0.9.1-1"));
    QCOMPARE(m_fake->actions.value(1),
             QStringLiteral("helper apply --source /var/tmp/surr-test/atualizacao/0.9.1 --from 0.9.0-1 --to 0.9.1-1"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("quit")));
    m_supervisor->helperLine(QStringLiteral("surr-update-helper 1"));
    m_supervisor->helperLine(QStringLiteral("stage preparing"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    // Only after everything is checked is the current daemon asked to leave.
    QCOMPARE(m_fake->actions.last(), QStringLiteral("quit"));
    QCOMPARE(m_supervisor->step(), QStringLiteral("waiting-old"));
    m_supervisor->daemonGone();
    QCOMPARE(m_fake->actions.mid(m_fake->actions.size() - 2),
             (QStringList{QStringLiteral("snapshot"), QStringLiteral("write install")}));
}

void UpdateSupervisorTest::runUntilInstalled()
{
    SURR_STEP(runUntilInstallSent());
    m_supervisor->helperLine(QStringLiteral("stage installing"));
    m_supervisor->helperLine(QStringLiteral("installed 0.9.1-1"));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("check 0.9.1"));
}

void UpdateSupervisorTest::runUntilNewDaemonStarts()
{
    SURR_STEP(runUntilInstalled());
    m_supervisor->filesChecked(true, {});
    QCOMPARE(m_fake->actions.last(), QStringLiteral("start-daemon"));
    QCOMPARE(m_supervisor->step(), QStringLiteral("starting-new"));
}

void UpdateSupervisorTest::bringPreviousBack(int expectedExit)
{
    // The previous daemon comes up again, answers, and only then comes the notice.
    QTRY_VERIFY(m_fake->actions.contains(QStringLiteral("start-daemon")));
    SURR_STEP(answerHealth({true, true, QStringLiteral("0.9.0"), QStringLiteral("bound")}));
    QCOMPARE(m_fake->exitCode, expectedExit);
}

void UpdateSupervisorTest::updatesAndConfirms()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth({true, false, QStringLiteral("0.9.1"), QStringLiteral("pending")})); // still starting
    SURR_STEP(answerHealth(good()));
    QCOMPARE(m_supervisor->step(), QStringLiteral("probation"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write commit")));
    SURR_STEP(answerHealth(good())); // up after the probation
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write commit"));
    m_supervisor->helperLine(QStringLiteral("done committed"));
    m_supervisor->helperFinished(0);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Updated));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify Surr updated")));
    for (const QString &never : {QStringLiteral("restore"), QStringLiteral("stop-daemon"), QStringLiteral("write rollback"),
                                 QStringLiteral("recover")}) {
        QVERIFY2(!m_fake->actions.contains(never), qPrintable(never));
    }
}

void UpdateSupervisorTest::passwordDismissedChangesNothing()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperFinished(126);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Cancelled));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify Update canceled")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("quit")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("start-daemon")));
}

void UpdateSupervisorTest::helperRefusalChangesNothing()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("error signature new: gpgv refused the signature"));
    m_supervisor->helperFinished(2);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::NothingChanged));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error The update did not start")));
    QVERIFY(m_fake->lastText.contains(QLatin1String("signature")));
    QVERIFY(m_fake->lastText.contains(QLatin1String("0.9.0")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("quit")));
}

void UpdateSupervisorTest::installFailureBringsThePreviousBack()
{
    SURR_STEP(runUntilInstallSent());
    // No "installed": the installation failed and the helper already went back by itself.
    m_supervisor->helperLine(QStringLiteral("stage installing"));
    m_supervisor->helperLine(QStringLiteral("stage rolling-back"));
    m_supervisor->helperLine(QStringLiteral("done rolled-back install-failed"));
    m_supervisor->helperFinished(4);
    QVERIFY(m_fake->actions.contains(QStringLiteral("restore")));
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error The update did not work")));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("went back to version 0.9.0")));
}

void UpdateSupervisorTest::badFilesRollBack()
{
    SURR_STEP(runUntilInstalled());
    m_supervisor->filesChecked(false, QStringLiteral("The new version's engine selftest failed."));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("stop-daemon"))); // the new one never came up
    m_supervisor->helperFinished(4);
    QVERIFY(m_fake->actions.contains(QStringLiteral("restore")));
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QLatin1String("engine selftest")));
}

void UpdateSupervisorTest::newDaemonThatNeverAnswersRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    // No answer until the deadline (300 ms in the test).
    for (int i = 0; i < 500 && !m_fake->actions.contains(QStringLiteral("write rollback")); ++i) {
        SURR_STEP(answerHealth({}));
    }
    QVERIFY(m_fake->actions.contains(QStringLiteral("write rollback")));
    const qsizetype stop = m_fake->actions.indexOf(QStringLiteral("stop-daemon"));
    QVERIFY(stop >= 0);
    QVERIFY(stop < m_fake->actions.indexOf(QStringLiteral("write rollback"))); // leaves before the swap
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("did not respond")));
}

void UpdateSupervisorTest::newDaemonThatExitsAtOnceRollsBackAtOnce()
{
    // The new process died on opening: the rollback starts at the first answer,
    // without waiting for the deadline (in the human proof, the broken 0.8.95
    // waited 60 s).
    UpdateSupervisor::Timing slow;
    slow.healthPollMs = 5;
    slow.healthDeadlineMs = 60 * 1000;
    m_supervisor->setTiming(slow);
    SURR_STEP(runUntilNewDaemonStarts());
    Health gone;
    gone.exited = true;
    SURR_STEP(answerHealth(gone));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY2(m_fake->lastText.contains(QStringLiteral("closed right after opening")), qPrintable(m_fake->lastText));
}

void UpdateSupervisorTest::previousDaemonThatExitsAtOnceIsReported()
{
    // After the rollback, the previous one also closes on opening: the notice
    // goes out at once, saying how to open it, without waiting for the deadline.
    UpdateSupervisor::Timing slow;
    slow.healthPollMs = 5;
    slow.healthDeadlineMs = 60 * 1000;
    m_supervisor->setTiming(slow);
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth({true, true, QStringLiteral("0.9.1"), QStringLiteral("failed")}));
    m_supervisor->helperFinished(4);
    QTRY_VERIFY(m_fake->actions.count(QStringLiteral("start-daemon")) == 2);
    Health gone;
    gone.exited = true;
    SURR_STEP(answerHealth(gone));
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::RolledBack));
    QVERIFY2(m_fake->lastText.contains(QStringLiteral("open it from the menu")), qPrintable(m_fake->lastText));
}

void UpdateSupervisorTest::failedShortcutRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth({true, true, QStringLiteral("0.9.1"), QStringLiteral("failed")}));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QLatin1String("shortcut")));
}

void UpdateSupervisorTest::wrongVersionRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth(good(QStringLiteral("0.9.0"))));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
}

void UpdateSupervisorTest::newDaemonThatDiesInProbationRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth(good()));
    SURR_STEP(answerHealth({})); // died during the 10 s
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    QVERIFY(m_fake->actions.contains(QStringLiteral("stop-daemon")));
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QLatin1String("first few seconds")));
}

void UpdateSupervisorTest::busyDaemonPostponesTheUpdate()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    // The daemon does not leave (long dictation): at the deadline, it asks it to stay...
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write cancel")));
    // ...and only cancels after it confirms: otherwise it would leave at the
    // end of the dictation with nobody to bring it back up.
    m_supervisor->daemonQuitCancelled(true);
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write cancel"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write install")));
    m_supervisor->helperLine(QStringLiteral("done cancelled"));
    m_supervisor->helperFinished(3);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Cancelled));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify Update postponed")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("start-daemon"))); // it never left
}

void UpdateSupervisorTest::daemonThatQuitsLateIsStartedAgain()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    m_supervisor->daemonQuitCancelled(true);
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write cancel"));
    m_supervisor->daemonGone(); // left anyway (the person used Quit)
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write install")));
    m_supervisor->helperFinished(3);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::Cancelled));
}

void UpdateSupervisorTest::daemonAlreadyLeavingLetsTheUpdateProceed()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    // The dictation ended at the same instant and it was already leaving: the
    // update proceeds, without canceling or starting anything.
    m_supervisor->daemonQuitCancelled(false);
    m_supervisor->daemonGone();
    QCOMPARE(m_fake->actions.mid(m_fake->actions.size() - 2),
             (QStringList{QStringLiteral("snapshot"), QStringLiteral("write install")}));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write cancel")));
}

void UpdateSupervisorTest::daemonThatNeitherStaysNorLeavesIsCancelled()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    m_supervisor->daemonQuitCancelled(false);
    // It neither confirmed it stays nor left: after the grace period, cancels without installing.
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("write cancel"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write install")));
    m_supervisor->helperFinished(3);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Cancelled));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("start-daemon")));
}

void UpdateSupervisorTest::unconfirmedCommitIsNotAnnouncedAsUpdated()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth(good()));
    SURR_STEP(answerHealth(good()));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write commit"));
    // The helper never finishes the confirmation.
    QTRY_VERIFY_WITH_TIMEOUT(m_fake->exitCode != -1, 3000);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Broken));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("notify Surr updated")));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error Update without final confirmation")));
}

void UpdateSupervisorTest::noHistorySnapshotNoInstall()
{
    m_fake->snapshotOk = false;
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    m_supervisor->daemonGone();
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write cancel"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write install")));
    m_supervisor->helperFinished(3);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::Cancelled));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("history")));
}

void UpdateSupervisorTest::helperDeathIsRecoveredRightAway()
{
    SURR_STEP(runUntilNewDaemonStarts());
    m_supervisor->helperFinished(-1); // died without undoing
    QVERIFY(m_fake->actions.contains(QStringLiteral("stop-daemon")));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("recover"));
    m_supervisor->recoverFinished(0);
    QVERIFY(m_fake->actions.contains(QStringLiteral("restore")));
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
}

void UpdateSupervisorTest::failedRollbackIsReported()
{
    SURR_STEP(runUntilInstalled());
    m_supervisor->filesChecked(false, QStringLiteral("x"));
    m_supervisor->helperLine(QStringLiteral("error rollback-failed apt-get failed"));
    m_supervisor->helperFinished(5);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Broken));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error The update was left half done")));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("next boot")));
    QVERIFY(m_fake->actions.contains(QStringLiteral("start-daemon")));
}

void UpdateSupervisorTest::failedRecoverIsReported()
{
    SURR_STEP(runUntilInstalled());
    m_supervisor->helperFinished(-1);
    QCOMPARE(m_fake->actions.last(), QStringLiteral("recover"));
    m_supervisor->recoverFinished(5);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Broken));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error The update was left half done")));
}

void UpdateSupervisorTest::failedCommitRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth(good()));
    SURR_STEP(answerHealth(good()));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write commit"));
    m_supervisor->helperFinished(4);
    QVERIFY(m_fake->actions.contains(QStringLiteral("stop-daemon")));
    QVERIFY(m_fake->actions.contains(QStringLiteral("restore")));
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
}

QTEST_GUILESS_MAIN(UpdateSupervisorTest)
#include "UpdateSupervisorTest.moc"
