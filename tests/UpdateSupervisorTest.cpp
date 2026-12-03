#include "UpdateSupervisor.h"

#include <QTest>

#include <memory>

using namespace surr;

// Uma falha num QVERIFY/QCOMPARE dentro de uma função auxiliar só sai DELA; o
// teste seguia em frente. Num laço que esperava o "rollback", isso girou sem
// fim e o log encheu o /tmp (7,4 GB em 2026-12-03). Cada passo auxiliar sai
// do teste também quando falha.
#define SURR_STEP(call)                                                                                                \
    do {                                                                                                               \
        call;                                                                                                          \
        if (QTest::currentTestFailed()) {                                                                              \
            return;                                                                                                    \
        }                                                                                                              \
    } while (false)

namespace {

using Health = UpdateSupervisor::Health;

/// O mundo de fora, em memória: grava cada ação, e o teste responde.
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
 * O supervisor da atualização: a ordem das coisas e a decisão de confirmar
 * ou voltar. Sem pkexec, sem D-Bus e sem processo nenhum: o backend falso
 * grava as ações e o teste faz o papel do ajudante e dos daemons.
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
    /// Do início até o "install": a senha, o ready, a saída do daemon atual.
    void runUntilInstallSent();
    /// E até o "installed", com a conferência dos arquivos pedida.
    void runUntilInstalled();
    /// Do "installed" até o daemon novo de pé (antes da prova de 10 s).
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
    m_supervisor->start(QStringLiteral("/var/tmp/surr-teste/atualizacao/0.9.1"), QStringLiteral("0.9.0-1"),
                        QStringLiteral("0.9.1-1"));
    QCOMPARE(m_fake->actions.value(1),
             QStringLiteral("helper apply --source /var/tmp/surr-teste/atualizacao/0.9.1 --from 0.9.0-1 --to 0.9.1-1"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("quit")));
    m_supervisor->helperLine(QStringLiteral("surr-update-helper 1"));
    m_supervisor->helperLine(QStringLiteral("stage preparing"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    // Só depois de tudo conferido o daemon atual é chamado a sair.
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
    // O daemon anterior sobe de novo, responde, e só então vem o aviso.
    QTRY_VERIFY(m_fake->actions.contains(QStringLiteral("start-daemon")));
    SURR_STEP(answerHealth({true, true, QStringLiteral("0.9.0"), QStringLiteral("bound")}));
    QCOMPARE(m_fake->exitCode, expectedExit);
}

void UpdateSupervisorTest::updatesAndConfirms()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth({true, false, QStringLiteral("0.9.1"), QStringLiteral("pending")})); // ainda subindo
    SURR_STEP(answerHealth(good()));
    QCOMPARE(m_supervisor->step(), QStringLiteral("probation"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write commit")));
    SURR_STEP(answerHealth(good())); // de pé depois da prova
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write commit"));
    m_supervisor->helperLine(QStringLiteral("done committed"));
    m_supervisor->helperFinished(0);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Updated));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify Surr atualizado")));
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
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify Atualização cancelada")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("quit")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("start-daemon")));
}

void UpdateSupervisorTest::helperRefusalChangesNothing()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("error signature novo: o gpgv recusou a assinatura"));
    m_supervisor->helperFinished(2);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::NothingChanged));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error A atualização não começou")));
    QVERIFY(m_fake->lastText.contains(QLatin1String("assinatura")));
    QVERIFY(m_fake->lastText.contains(QLatin1String("0.9.0")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("quit")));
}

void UpdateSupervisorTest::installFailureBringsThePreviousBack()
{
    SURR_STEP(runUntilInstallSent());
    // Sem o "installed": a instalação falhou e o ajudante já voltou sozinho.
    m_supervisor->helperLine(QStringLiteral("stage installing"));
    m_supervisor->helperLine(QStringLiteral("stage rolling-back"));
    m_supervisor->helperLine(QStringLiteral("done rolled-back install-failed"));
    m_supervisor->helperFinished(4);
    QVERIFY(m_fake->actions.contains(QStringLiteral("restore")));
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error A atualização não deu certo")));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("voltou para a versão 0.9.0")));
}

void UpdateSupervisorTest::badFilesRollBack()
{
    SURR_STEP(runUntilInstalled());
    m_supervisor->filesChecked(false, QStringLiteral("O autoteste do motor da versão nova falhou."));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("stop-daemon"))); // o novo nem subiu
    m_supervisor->helperFinished(4);
    QVERIFY(m_fake->actions.contains(QStringLiteral("restore")));
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QLatin1String("autoteste do motor")));
}

void UpdateSupervisorTest::newDaemonThatNeverAnswersRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    // Sem resposta até o prazo (300 ms no teste).
    for (int i = 0; i < 500 && !m_fake->actions.contains(QStringLiteral("write rollback")); ++i) {
        SURR_STEP(answerHealth({}));
    }
    QVERIFY(m_fake->actions.contains(QStringLiteral("write rollback")));
    const qsizetype stop = m_fake->actions.indexOf(QStringLiteral("stop-daemon"));
    QVERIFY(stop >= 0);
    QVERIFY(stop < m_fake->actions.indexOf(QStringLiteral("write rollback"))); // sai antes da troca
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("não respondeu")));
}

void UpdateSupervisorTest::newDaemonThatExitsAtOnceRollsBackAtOnce()
{
    // O processo novo morreu ao abrir: a volta começa na primeira resposta, sem
    // esperar o prazo (na prova humana, a 0.8.95 quebrada esperou 60 s).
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
    QVERIFY2(m_fake->lastText.contains(QStringLiteral("fechou logo ao abrir")), qPrintable(m_fake->lastText));
}

void UpdateSupervisorTest::previousDaemonThatExitsAtOnceIsReported()
{
    // Depois da volta, o anterior também fecha ao abrir: o aviso sai na hora,
    // dizendo como abri-lo, sem esperar o prazo.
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
    QVERIFY2(m_fake->lastText.contains(QStringLiteral("abra-o pelo menu")), qPrintable(m_fake->lastText));
}

void UpdateSupervisorTest::failedShortcutRollsBack()
{
    SURR_STEP(runUntilNewDaemonStarts());
    SURR_STEP(answerHealth({true, true, QStringLiteral("0.9.1"), QStringLiteral("failed")}));
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QLatin1String("atalho")));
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
    SURR_STEP(answerHealth({})); // caiu durante os 10 s
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write rollback"));
    QVERIFY(m_fake->actions.contains(QStringLiteral("stop-daemon")));
    m_supervisor->helperFinished(4);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::RolledBack));
    QVERIFY(m_fake->lastText.contains(QLatin1String("primeiros segundos")));
}

void UpdateSupervisorTest::busyDaemonPostponesTheUpdate()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    // O daemon não sai (ditado longo): no prazo, pede que ele fique...
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write cancel")));
    // ...e só cancela depois de ele confirmar: senão ele sairia no fim do
    // ditado sem ninguém para subi-lo.
    m_supervisor->daemonQuitCancelled(true);
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write cancel"));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write install")));
    m_supervisor->helperLine(QStringLiteral("done cancelled"));
    m_supervisor->helperFinished(3);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Cancelled));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify Atualização adiada")));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("start-daemon"))); // ele nunca saiu
}

void UpdateSupervisorTest::daemonThatQuitsLateIsStartedAgain()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    m_supervisor->daemonQuitCancelled(true);
    QCOMPARE(m_fake->actions.last(), QStringLiteral("write cancel"));
    m_supervisor->daemonGone(); // saiu mesmo assim (a pessoa usou Sair)
    QVERIFY(!m_fake->actions.contains(QStringLiteral("write install")));
    m_supervisor->helperFinished(3);
    SURR_STEP(bringPreviousBack(UpdateSupervisor::Cancelled));
}

void UpdateSupervisorTest::daemonAlreadyLeavingLetsTheUpdateProceed()
{
    m_supervisor->start(QStringLiteral("/d"), QStringLiteral("0.9.0-1"), QStringLiteral("0.9.1-1"));
    m_supervisor->helperLine(QStringLiteral("ready"));
    QTRY_COMPARE(m_fake->actions.last(), QStringLiteral("cancel-quit"));
    // O ditado terminou no mesmo instante e ele já estava saindo: a
    // atualização segue, sem cancelar nem subir nada.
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
    // Nem confirmou que fica, nem saiu: na tolerância, cancela sem instalar.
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
    // O ajudante nunca termina a confirmação.
    QTRY_VERIFY_WITH_TIMEOUT(m_fake->exitCode != -1, 3000);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Broken));
    QVERIFY(!m_fake->actions.contains(QStringLiteral("notify Surr atualizado")));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error Atualização sem confirmação final")));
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
    QVERIFY(m_fake->lastText.contains(QStringLiteral("histórico")));
}

void UpdateSupervisorTest::helperDeathIsRecoveredRightAway()
{
    SURR_STEP(runUntilNewDaemonStarts());
    m_supervisor->helperFinished(-1); // morreu sem desfazer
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
    m_supervisor->helperLine(QStringLiteral("error rollback-failed o apt-get falhou"));
    m_supervisor->helperFinished(5);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Broken));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error A atualização ficou pela metade")));
    QVERIFY(m_fake->lastText.contains(QStringLiteral("próximo boot")));
    QVERIFY(m_fake->actions.contains(QStringLiteral("start-daemon")));
}

void UpdateSupervisorTest::failedRecoverIsReported()
{
    SURR_STEP(runUntilInstalled());
    m_supervisor->helperFinished(-1);
    QCOMPARE(m_fake->actions.last(), QStringLiteral("recover"));
    m_supervisor->recoverFinished(5);
    QCOMPARE(m_fake->exitCode, int(UpdateSupervisor::Broken));
    QVERIFY(m_fake->actions.contains(QStringLiteral("notify-error A atualização ficou pela metade")));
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
