#include "DictationStateMachine.h"

#include <QSignalSpy>
#include <QTest>

using namespace surr;
using State = DictationStateMachine::State;
using AbortReason = DictationStateMachine::AbortReason;

/**
 * Fast press/release races are nearly impossible to reproduce by hand in a
 * Wayland session, and on Wayland you cannot even simulate the key. That is
 * why the state machine knows nothing about audio or the network: here the
 * events arrive in the exact order we want to test.
 */
class DictationStateMachineTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m = new DictationStateMachine(this);
        // Without debounce and without a minimum, the flow tests stay synchronous.
        m->setReleaseDebounceMs(0);
        m->setMinimumHoldMs(0);
    }

    void cleanup() { delete m; m = nullptr; }

    void fullCycle();
    void pressWhileTranscribingIsIgnored();
    void releaseWithoutPressIsIgnored();
    void autoRepeatDoesNotRestart();
    void releaseBeforeCaptureStarted();
    void releaseBeforeCaptureStartedAndTooShort();
    void tooShortNeverReachesTranscription();
    void debounceSwallowsBounce();
    void cancelDuringRecording();
    void shutdownDuringTranscription();
    void emptyTranscriptionAborts();
    void deliveryFailureReturnsToIdle();
    void runIdIncrementsPerCycle();
    void errorLeavesMachineImmediatelyUsable();

private:
    /// Drives the machine to Transcribing.
    void driveToTranscribing()
    {
        m->onShortcutPressed();
        m->onCaptureStarted();
        m->onShortcutReleased();
        m->onCaptureFinalized(QStringLiteral("/tmp/a.wav"), 1.0);
    }

    DictationStateMachine *m = nullptr;
};

void DictationStateMachineTest::fullCycle()
{
    QSignalSpy started(m, &DictationStateMachine::startCaptureRequested);
    QSignalSpy stopped(m, &DictationStateMachine::stopCaptureRequested);
    QSignalSpy transcribe(m, &DictationStateMachine::transcriptionRequested);
    QSignalSpy deliver(m, &DictationStateMachine::deliveryRequested);
    QSignalSpy completed(m, &DictationStateMachine::cycleCompleted);

    QCOMPARE(m->state(), State::Idle);

    m->onShortcutPressed();
    QCOMPARE(m->state(), State::Recording);
    QCOMPARE(started.count(), 1);

    m->onCaptureStarted();
    QCOMPARE(m->state(), State::Recording);

    m->onShortcutReleased();
    QCOMPARE(m->state(), State::FinalizingAudio);
    QCOMPARE(stopped.count(), 1);

    m->onCaptureFinalized(QStringLiteral("/tmp/a.wav"), 2.0);
    QCOMPARE(m->state(), State::Transcribing);
    QCOMPARE(transcribe.count(), 1);
    QCOMPARE(transcribe.first().at(1).toString(), QStringLiteral("/tmp/a.wav"));

    m->onTranscriptionSucceeded(QStringLiteral("hello world"));
    QCOMPARE(m->state(), State::Delivering);
    QCOMPARE(deliver.count(), 1);
    QCOMPARE(deliver.first().at(1).toString(), QStringLiteral("hello world"));

    m->onDeliveryFinished(true);
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(completed.count(), 1);
    // The delivered text must reach cycleCompleted: it feeds the history and
    // the success notification.
    QCOMPARE(completed.first().at(1).toString(), QStringLiteral("hello world"));
    QCOMPARE(completed.first().at(2).toBool(), true);
}

void DictationStateMachineTest::pressWhileTranscribingIsIgnored()
{
    driveToTranscribing();
    QCOMPARE(m->state(), State::Transcribing);

    QSignalSpy started(m, &DictationStateMachine::startCaptureRequested);
    const quint64 idBefore = m->runId();

    // Pressing again during transcription must not open a second recording:
    // there would be two concurrent transcriptions and two pastes.
    m->onShortcutPressed();
    m->onShortcutReleased();

    QCOMPARE(m->state(), State::Transcribing);
    QCOMPARE(started.count(), 0);
    QCOMPARE(m->runId(), idBefore);
}

void DictationStateMachineTest::releaseWithoutPressIsIgnored()
{
    QSignalSpy stopped(m, &DictationStateMachine::stopCaptureRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);

    m->onShortcutReleased();

    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(stopped.count(), 0);
    QCOMPARE(aborted.count(), 0);
}

void DictationStateMachineTest::autoRepeatDoesNotRestart()
{
    QSignalSpy started(m, &DictationStateMachine::startCaptureRequested);

    m->onShortcutPressed();
    m->onCaptureStarted();
    // Even if a backend passed the repeat along as a press, the Recording
    // state already makes it harmless.
    for (int i = 0; i < 20; ++i) {
        m->onShortcutPressed();
    }

    QCOMPARE(started.count(), 1);
    QCOMPARE(m->state(), State::Recording);

    m->onShortcutReleased();
    QCOMPARE(m->state(), State::FinalizingAudio);
}

void DictationStateMachineTest::releaseBeforeCaptureStarted()
{
    // Capture takes ~140 ms to the first sample. Releasing before that is
    // common, and the stop request must not get lost.
    QSignalSpy stopped(m, &DictationStateMachine::stopCaptureRequested);

    m->onShortcutPressed();
    m->onShortcutReleased();

    // Still recording: there is nothing to stop until the device opens.
    QCOMPARE(m->state(), State::Recording);
    QCOMPARE(stopped.count(), 0);

    m->onCaptureStarted();

    // As soon as it opens, the pending stop is carried out.
    QCOMPARE(m->state(), State::FinalizingAudio);
    QCOMPARE(stopped.count(), 1);
}

void DictationStateMachineTest::releaseBeforeCaptureStartedAndTooShort()
{
    m->setMinimumHoldMs(10'000); // any tap is too short

    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    QSignalSpy abortCapture(m, &DictationStateMachine::abortCaptureRequested);
    QSignalSpy stopped(m, &DictationStateMachine::stopCaptureRequested);

    m->onShortcutPressed();
    m->onShortcutReleased();

    // Too short and no audio yet: it aborts at once, without waiting for the
    // device to open just to discard later.
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(abortCapture.count(), 1);
    QCOMPARE(stopped.count(), 0);
    QCOMPARE(aborted.count(), 1);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::TooShort);
}

void DictationStateMachineTest::tooShortNeverReachesTranscription()
{
    m->setMinimumHoldMs(10'000);

    QSignalSpy transcribe(m, &DictationStateMachine::transcriptionRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);

    m->onShortcutPressed();
    m->onCaptureStarted();
    m->onShortcutReleased();

    QCOMPARE(m->state(), State::Idle);
    // Each API call costs at least 10 s of billed audio; an accidental tap
    // must not become a request.
    QCOMPARE(transcribe.count(), 0);
    QCOMPARE(aborted.count(), 1);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::TooShort);
}

void DictationStateMachineTest::debounceSwallowsBounce()
{
    m->setReleaseDebounceMs(80);

    QSignalSpy stopped(m, &DictationStateMachine::stopCaptureRequested);

    m->onShortcutPressed();
    m->onCaptureStarted();

    m->onShortcutReleased();
    // Still inside the window: nothing happened.
    QCOMPARE(m->state(), State::Recording);
    QCOMPARE(stopped.count(), 0);

    // A press inside the window undoes the release: it was a bounce.
    m->onShortcutPressed();
    QTest::qWait(150);
    QCOMPARE(m->state(), State::Recording);
    QCOMPARE(stopped.count(), 0);

    // A release that is not followed by a press really ends it.
    m->onShortcutReleased();
    QTRY_COMPARE(m->state(), State::FinalizingAudio);
    QCOMPARE(stopped.count(), 1);
}

void DictationStateMachineTest::cancelDuringRecording()
{
    QSignalSpy abortCapture(m, &DictationStateMachine::abortCaptureRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    QSignalSpy transcribe(m, &DictationStateMachine::transcriptionRequested);

    m->onShortcutPressed();
    m->onCaptureStarted();
    m->cancel();

    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(abortCapture.count(), 1);
    QCOMPARE(transcribe.count(), 0);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::Cancelled);
}

void DictationStateMachineTest::shutdownDuringTranscription()
{
    driveToTranscribing();

    QSignalSpy cancelReq(m, &DictationStateMachine::transcriptionCancelRequested);
    QSignalSpy deliver(m, &DictationStateMachine::deliveryRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);

    m->requestShutdown();

    // Closing the application in the middle of a transcription must not paste
    // text into some random window afterwards.
    QCOMPARE(cancelReq.count(), 1);
    QCOMPARE(deliver.count(), 0);
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::ShuttingDown);

    // And after requesting shutdown, the key starts nothing anymore.
    QSignalSpy started(m, &DictationStateMachine::startCaptureRequested);
    m->onShortcutPressed();
    QCOMPARE(started.count(), 0);
}

void DictationStateMachineTest::emptyTranscriptionAborts()
{
    driveToTranscribing();

    QSignalSpy deliver(m, &DictationStateMachine::deliveryRequested);
    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);

    // Whitespace alone is not text: pasting it would erase the user's
    // selection for nothing in return.
    m->onTranscriptionSucceeded(QStringLiteral("   \n  "));

    QCOMPARE(deliver.count(), 0);
    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(aborted.count(), 1);
}

void DictationStateMachineTest::deliveryFailureReturnsToIdle()
{
    driveToTranscribing();
    m->onTranscriptionSucceeded(QStringLiteral("text"));
    QCOMPARE(m->state(), State::Delivering);

    QSignalSpy aborted(m, &DictationStateMachine::cycleAborted);
    m->onDeliveryFailed(QStringLiteral("no permission"));

    QCOMPARE(m->state(), State::Idle);
    QCOMPARE(aborted.first().at(1).value<AbortReason>(), AbortReason::DeliveryError);
}

void DictationStateMachineTest::runIdIncrementsPerCycle()
{
    const quint64 first = [this] {
        m->onShortcutPressed();
        return m->runId();
    }();
    m->onCaptureStarted();
    m->onShortcutReleased();
    m->onCaptureFinalized(QStringLiteral("/tmp/a.wav"), 1.0);
    m->onTranscriptionSucceeded(QStringLiteral("one"));
    m->onDeliveryFinished(true);

    m->onShortcutPressed();
    // The runId is what allows discarding late events from an old cycle.
    QCOMPARE(m->runId(), first + 1);
}

void DictationStateMachineTest::errorLeavesMachineImmediatelyUsable()
{
    driveToTranscribing();
    m->onTranscriptionFailed(QStringLiteral("network down"));
    QCOMPARE(m->state(), State::Idle);

    // A truly recoverable error: the key responds right after, with no need
    // for confirmation or a restart.
    QSignalSpy started(m, &DictationStateMachine::startCaptureRequested);
    m->onShortcutPressed();
    QCOMPARE(started.count(), 1);
    QCOMPARE(m->state(), State::Recording);
}

QTEST_MAIN(DictationStateMachineTest)
#include "DictationStateMachineTest.moc"
