#include "DictationStateMachine.h"

#include <QSignalSpy>
#include <QTest>

using namespace surr;
using State = DictationStateMachine::State;
using AbortReason = DictationStateMachine::AbortReason;
using Mode = DictationStateMachine::ShortcutMode;

/**
 * As etapas e os modos da 0.2: análise (VAD), pós-processamento, modos
 * alternar e híbrido, controle externo. Os testes da 0.1.0 ficam intactos em
 * DictationStateMachineTest.cpp; aqui é uma função por corrida nova.
 */
class DictationStateMachineStagesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m = new DictationStateMachine(this);
        m->setReleaseDebounceMs(0);
        m->setMinimumHoldMs(0);
    }
    void cleanup()
    {
        delete m;
        m = nullptr;
    }

    void stagesOffKeepTheOldSequence();
    void analysisPassesTrimmedAudioToTranscription();
    void noSpeechEndsCycleWithoutTranscribing();
    void analysisFailureFallsBackToOriginalAudio();
    void cancelDuringAnalysisIgnoresLateResult();
    void transcriptionRejectedAsNoSpeech();
    void postProcessRefinesBeforeDelivery();
    void postProcessFailureDeliversOriginal();
    void postProcessEmptyDeliversOriginal();
    void cancelDuringPostProcess();
    void cancelAnsweredSynchronouslyNeverDelivers();
    void shutdownAnsweredSynchronouslyNeverDelivers();
    void pressDuringPostProcessIsIgnored();
    void postProcessAlwaysAppliesToKeyCycles();
    void postProcessShortcutRequestsRefinement();
    void toggleModePressStartsPressStops();
    void hybridTapLatchesUntilNextPress();
    void hybridLongHoldStopsOnRelease();
    void hybridMediumHoldIsTooShort();
    void externalStartHasNoMinimum();
    void externalStopBeforeCaptureStarts();
    void toggleExternalStartsThenStops();
    void externalStartWhileBusyIsIgnored();

private:
    void driveToFinalized()
    {
        m->onShortcutPressed();
        m->onCaptureStarted();
        m->onShortcutReleased();
        m->onCaptureFinalized(QStringLiteral("/tmp/a.wav"), 1.0);
    }
    void driveToPostProcessing()
    {
        m->startExternal(true);
        m->onCaptureStarted();
        m->stopExternal();
        m->onCaptureFinalized(QStringLiteral("/tmp/a.wav"), 1.0);
        m->onTranscriptionSucceeded(QStringLiteral("texto bruto"));
    }

    DictationStateMachine *m = nullptr;
};

void DictationStateMachineStagesTest::stagesOffKeepTheOldSequence()
{
    QSignalSpy analysis(m, &DictationStateMachine::analysisRequested);
    QSignalSpy transcription(m, &DictationStateMachine::transcriptionRequested);
    QSignalSpy refine(m, &DictationStateMachine::postProcessRequested);
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    QVERIFY(!m->analysisEnabled());
    driveToFinalized();
    QCOMPARE(analysis.count(), 0);
    QCOMPARE(transcription.count(), 1); // logo depois de onCaptureFinalized
    QCOMPARE(m->state(), State::Transcribing);
    m->onTranscriptionSucceeded(QStringLiteral("olá"));
    QCOMPARE(refine.count(), 0);
    QCOMPARE(delivery.count(), 1);
}

void DictationStateMachineStagesTest::analysisPassesTrimmedAudioToTranscription()
{
    m->setAnalysisEnabled(true);
    QSignalSpy analysis(m, &DictationStateMachine::analysisRequested);
    QSignalSpy transcription(m, &DictationStateMachine::transcriptionRequested);
    driveToFinalized();
    QCOMPARE(m->state(), State::Analyzing);
    QCOMPARE(analysis.count(), 1);
    QCOMPARE(analysis.first().at(1).toString(), QStringLiteral("/tmp/a.wav"));
    QCOMPARE(transcription.count(), 0);
    m->onAnalysisFinished(1500, QStringLiteral("/tmp/a.recorte.wav"));
    QCOMPARE(m->state(), State::Transcribing);
    QCOMPARE(transcription.first().at(1).toString(), QStringLiteral("/tmp/a.recorte.wav"));
}

void DictationStateMachineStagesTest::noSpeechEndsCycleWithoutTranscribing()
{
    m->setAnalysisEnabled(true);
    m->setMinSpeechMs(250);
    QSignalSpy transcription(m, &DictationStateMachine::transcriptionRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    driveToFinalized();
    m->onAnalysisFinished(120, QString());
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(transcription.count(), 0);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::NoSpeech);
    QCOMPARE(aborted.first().at(2).toString(), QStringLiteral("Não ouvi fala"));
}

void DictationStateMachineStagesTest::analysisFailureFallsBackToOriginalAudio()
{
    m->setAnalysisEnabled(true);
    QSignalSpy transcription(m, &DictationStateMachine::transcriptionRequested);
    driveToFinalized();
    m->onAnalysisFailed();
    QCOMPARE(m->state(), State::Transcribing);
    QCOMPARE(transcription.first().at(1).toString(), QStringLiteral("/tmp/a.wav"));
}

void DictationStateMachineStagesTest::cancelDuringAnalysisIgnoresLateResult()
{
    m->setAnalysisEnabled(true);
    QSignalSpy cancelVad(m, &DictationStateMachine::analysisCancelRequested);
    QSignalSpy transcription(m, &DictationStateMachine::transcriptionRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    driveToFinalized();
    m->cancel();
    QCOMPARE(cancelVad.count(), 1);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::Cancelled);
    m->onAnalysisFinished(3000, QString()); // chega atrasado
    QCOMPARE(transcription.count(), 0);
    QCOMPARE(m->state(), State::Idle);
}

void DictationStateMachineStagesTest::transcriptionRejectedAsNoSpeech()
{
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    driveToFinalized();
    m->onTranscriptionRejectedAsNoSpeech();
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(delivery.count(), 0);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::NoSpeech);
}

void DictationStateMachineStagesTest::postProcessRefinesBeforeDelivery()
{
    QSignalSpy refine(m, &DictationStateMachine::postProcessRequested);
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    QSignalSpy done(m, &DictationStateMachine::cycleCompleted);
    driveToPostProcessing();
    QCOMPARE(m->state(), State::PostProcessing);
    QCOMPARE(refine.first().at(1).toString(), QStringLiteral("texto bruto"));
    QCOMPARE(delivery.count(), 0);
    m->onPostProcessFinished(QStringLiteral("Texto refinado."));
    QCOMPARE(delivery.first().at(1).toString(), QStringLiteral("Texto refinado."));
    m->onDeliveryFinished(true);
    QCOMPARE(done.first().at(1).toString(), QStringLiteral("Texto refinado."));
}

void DictationStateMachineStagesTest::postProcessFailureDeliversOriginal()
{
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    driveToPostProcessing();
    m->onPostProcessFailed(QStringLiteral("prazo"));
    QCOMPARE(m->state(), State::Delivering);
    QCOMPARE(delivery.first().at(1).toString(), QStringLiteral("texto bruto"));
}

void DictationStateMachineStagesTest::postProcessEmptyDeliversOriginal()
{
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    driveToPostProcessing();
    m->onPostProcessFinished(QStringLiteral("   "));
    QCOMPARE(delivery.first().at(1).toString(), QStringLiteral("texto bruto"));
}

void DictationStateMachineStagesTest::cancelDuringPostProcess()
{
    QSignalSpy cancelLlm(m, &DictationStateMachine::postProcessCancelRequested);
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    driveToPostProcessing();
    m->cancel();
    QCOMPARE(cancelLlm.count(), 1);
    QCOMPARE(m->state(), State::Idle);
    m->onPostProcessFinished(QStringLiteral("tarde demais"));
    QCOMPARE(delivery.count(), 0);
}

// Regressão (revisão da 0.2): o LlmClient responde ao cancelamento na hora,
// dentro do próprio sinal. Se a máquina ainda estivesse em PostProcessing, a
// "falha" levaria à entrega do texto que o usuário acabou de cancelar.
void DictationStateMachineStagesTest::cancelAnsweredSynchronouslyNeverDelivers()
{
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    driveToPostProcessing();
    const auto c = connect(m, &DictationStateMachine::postProcessCancelRequested, this,
                           [this] { m->onPostProcessFailed(QStringLiteral("cancelado")); });
    m->cancel();
    disconnect(c);
    QCOMPARE(delivery.count(), 0);
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(aborted.count(), 1);
    QCOMPARE(aborted.at(0).at(1).value<DictationStateMachine::AbortReason>(),
             DictationStateMachine::AbortReason::Cancelled);
}

void DictationStateMachineStagesTest::shutdownAnsweredSynchronouslyNeverDelivers()
{
    QSignalSpy delivery(m, &DictationStateMachine::deliveryRequested);
    driveToPostProcessing();
    const auto c = connect(m, &DictationStateMachine::postProcessCancelRequested, this,
                           [this] { m->onPostProcessFailed(QStringLiteral("cancelado")); });
    m->requestShutdown();
    disconnect(c);
    QCOMPARE(delivery.count(), 0);
}

void DictationStateMachineStagesTest::pressDuringPostProcessIsIgnored()
{
    QSignalSpy start(m, &DictationStateMachine::startCaptureRequested);
    driveToPostProcessing();
    m->onShortcutPressed();
    m->toggleExternal(false);
    m->startExternal(false);
    QCOMPARE(start.count(), 1);
    QCOMPARE(m->state(), State::PostProcessing);
}

void DictationStateMachineStagesTest::postProcessAlwaysAppliesToKeyCycles()
{
    m->setPostProcessAlways(true);
    QSignalSpy refine(m, &DictationStateMachine::postProcessRequested);
    driveToFinalized();
    m->onTranscriptionSucceeded(QStringLiteral("x"));
    QCOMPARE(refine.count(), 1);
}

void DictationStateMachineStagesTest::postProcessShortcutRequestsRefinement()
{
    QSignalSpy refine(m, &DictationStateMachine::postProcessRequested);
    m->onPostProcessShortcutPressed();
    QVERIFY(m->postProcessThisCycle());
    m->onCaptureStarted();
    m->onPostProcessShortcutReleased();
    m->onCaptureFinalized(QStringLiteral("/tmp/a.wav"), 1.0);
    m->onTranscriptionSucceeded(QStringLiteral("x"));
    QCOMPARE(refine.count(), 1);
    // O ciclo seguinte, pela tecla normal, não refina.
    m->onPostProcessFinished(QStringLiteral("y"));
    m->onDeliveryFinished(false);
    driveToFinalized();
    m->onTranscriptionSucceeded(QStringLiteral("z"));
    QCOMPARE(refine.count(), 1);
}

void DictationStateMachineStagesTest::toggleModePressStartsPressStops()
{
    m->setShortcutMode(Mode::Toggle);
    m->setMinimumHoldMs(450);
    QSignalSpy stop(m, &DictationStateMachine::stopCaptureRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    m->onShortcutPressed();
    m->onCaptureStarted();
    m->onShortcutReleased(); // soltar não faz nada
    QCOMPARE(m->state(), State::Recording);
    m->onShortcutPressed(); // segundo aperto encerra, mesmo antes de 450 ms
    QCOMPARE(m->state(), State::FinalizingAudio);
    QCOMPARE(stop.count(), 1);
    QCOMPARE(aborted.count(), 0);
}

void DictationStateMachineStagesTest::hybridTapLatchesUntilNextPress()
{
    m->setShortcutMode(Mode::Hybrid);
    m->setHybridTapMs(300);
    m->setMinimumHoldMs(450);
    QSignalSpy stop(m, &DictationStateMachine::stopCaptureRequested);
    m->onShortcutPressed();
    m->onCaptureStarted();
    m->onShortcutReleased(); // toque curto: trava
    QCOMPARE(m->state(), State::Recording);
    QCOMPARE(stop.count(), 0);
    m->onShortcutPressed(); // próximo aperto encerra
    QCOMPARE(stop.count(), 1);
    QCOMPARE(m->state(), State::FinalizingAudio);
    m->onShortcutReleased(); // o soltar desse aperto não faz nada
    QCOMPARE(m->state(), State::FinalizingAudio);
}

void DictationStateMachineStagesTest::hybridLongHoldStopsOnRelease()
{
    m->setShortcutMode(Mode::Hybrid);
    m->setHybridTapMs(100);
    m->setMinimumHoldMs(150);
    QSignalSpy stop(m, &DictationStateMachine::stopCaptureRequested);
    m->onShortcutPressed();
    m->onCaptureStarted();
    QTest::qWait(200);
    m->onShortcutReleased();
    QCOMPARE(stop.count(), 1);
    QCOMPARE(m->state(), State::FinalizingAudio);
}

void DictationStateMachineStagesTest::hybridMediumHoldIsTooShort()
{
    // Entre o toque-limite e o mínimo: nem trava nem vale como ditado.
    m->setShortcutMode(Mode::Hybrid);
    m->setHybridTapMs(100);
    m->setMinimumHoldMs(400);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    m->onShortcutPressed();
    m->onCaptureStarted();
    QTest::qWait(200);
    m->onShortcutReleased();
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::TooShort);
}

void DictationStateMachineStagesTest::externalStartHasNoMinimum()
{
    m->setMinimumHoldMs(450);
    QSignalSpy stop(m, &DictationStateMachine::stopCaptureRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    m->startExternal(false);
    m->onCaptureStarted();
    m->stopExternal();
    QCOMPARE(stop.count(), 1);
    QCOMPARE(aborted.count(), 0);
}

void DictationStateMachineStagesTest::externalStopBeforeCaptureStarts()
{
    QSignalSpy stop(m, &DictationStateMachine::stopCaptureRequested);
    m->startExternal(false);
    m->stopExternal(); // o microfone ainda não abriu
    QCOMPARE(m->state(), State::Recording);
    QCOMPARE(stop.count(), 0);
    m->onCaptureStarted();
    QCOMPARE(stop.count(), 1);
    QCOMPARE(m->state(), State::FinalizingAudio);
}

void DictationStateMachineStagesTest::toggleExternalStartsThenStops()
{
    QSignalSpy start(m, &DictationStateMachine::startCaptureRequested);
    QSignalSpy stop(m, &DictationStateMachine::stopCaptureRequested);
    m->toggleExternal(false);
    QCOMPARE(start.count(), 1);
    m->onCaptureStarted();
    m->toggleExternal(false);
    QCOMPARE(stop.count(), 1);
}

void DictationStateMachineStagesTest::externalStartWhileBusyIsIgnored()
{
    QSignalSpy start(m, &DictationStateMachine::startCaptureRequested);
    driveToFinalized(); // transcrevendo
    m->startExternal(false);
    m->toggleExternal(false);
    QCOMPARE(start.count(), 1);
    QCOMPARE(m->state(), State::Transcribing);
}

QTEST_GUILESS_MAIN(DictationStateMachineStagesTest)
#include "DictationStateMachineStagesTest.moc"
