#include "DictationStateMachine.h"

#include <KLocalizedString>

#include <QTimer>

#include <limits>

namespace surr {

namespace {
constexpr int kDefaultMinimumHoldMs = 450;
constexpr int kDefaultReleaseDebounceMs = 60;
constexpr int kDefaultHybridTapMs = 300;
constexpr int kDefaultMinSpeechMs = 250;
} // namespace

struct DictationStateMachine::Private {
    State state = State::Idle;
    quint64 runId = 0;

    int minimumHoldMs = kDefaultMinimumHoldMs;
    int releaseDebounceMs = kDefaultReleaseDebounceMs;

    /// Key stopwatch. The minimum duration is measured here, not on the audio:
    /// the capture takes ~140 ms to the first sample, and charging the user for
    /// that would turn 0.55 s of key press into 0.4 s of audio and get it
    /// discarded.
    QElapsedTimer holdTimer;

    /// The key was released before the microphone opened.
    bool pendingStop = false;
    /// The capture confirmed that samples arrived.
    bool captureLive = false;
    /// Shutting down: do not start anything new.
    bool shuttingDown = false;
    /// Text delivered in the current cycle, to report in `cycleCompleted`.
    QString deliveredText;

    // --- 0.2 ---
    ShortcutMode mode = ShortcutMode::Hold;
    int hybridTapMs = kDefaultHybridTapMs;
    bool analysisEnabled = false;
    int minSpeechMs = kDefaultMinSpeechMs;
    bool postProcessAlways = false;
    /// The current cycle goes through post-processing.
    bool postProcess = false;
    /// The current cycle ends without a minimum time (command line, toggle
    /// mode, recording latched in hybrid mode).
    bool noMinimum = false;
    /// Hybrid mode: a short tap latched the recording until the next press.
    bool latched = false;
    /// Original WAV of the cycle, to carry on with it if the VAD fails.
    QString capturedPath;
    /// Text before post-processing: what gets delivered if it fails.
    QString textBeforePostProcess;

    QTimer *releaseTimer = nullptr;
};

DictationStateMachine::DictationStateMachine(QObject *parent)
    : QObject(parent), d(new Private)
{
    d->releaseTimer = new QTimer(this);
    d->releaseTimer->setSingleShot(true);
    d->releaseTimer->setInterval(d->releaseDebounceMs);
    connect(d->releaseTimer, &QTimer::timeout, this, [this] { beginStop(); });
}

DictationStateMachine::~DictationStateMachine() { delete d; }

DictationStateMachine::State DictationStateMachine::state() const { return d->state; }
quint64 DictationStateMachine::runId() const { return d->runId; }

void DictationStateMachine::setMinimumHoldMs(int ms) { d->minimumHoldMs = qMax(0, ms); }
int DictationStateMachine::minimumHoldMs() const { return d->minimumHoldMs; }

void DictationStateMachine::setReleaseDebounceMs(int ms)
{
    d->releaseDebounceMs = qMax(0, ms);
    d->releaseTimer->setInterval(d->releaseDebounceMs);
}
int DictationStateMachine::releaseDebounceMs() const { return d->releaseDebounceMs; }

void DictationStateMachine::setShortcutMode(ShortcutMode mode) { d->mode = mode; }
DictationStateMachine::ShortcutMode DictationStateMachine::shortcutMode() const { return d->mode; }
void DictationStateMachine::setHybridTapMs(int ms) { d->hybridTapMs = qMax(0, ms); }
void DictationStateMachine::setAnalysisEnabled(bool enabled) { d->analysisEnabled = enabled; }
bool DictationStateMachine::analysisEnabled() const { return d->analysisEnabled; }
void DictationStateMachine::setMinSpeechMs(int ms) { d->minSpeechMs = qMax(0, ms); }
void DictationStateMachine::setPostProcessAlways(bool always) { d->postProcessAlways = always; }
bool DictationStateMachine::postProcessThisCycle() const { return d->postProcess; }

void DictationStateMachine::setState(State next)
{
    if (d->state == next) {
        return;
    }
    d->state = next;
    Q_EMIT stateChanged(next);
}

void DictationStateMachine::onShortcutPressed()
{
    // A press that arrives within the debounce window undoes the release: it
    // was a bounce, not a new dictation.
    if (d->releaseTimer->isActive()) {
        d->releaseTimer->stop();
        return;
    }

    if (d->shuttingDown) {
        return;
    }

    // Toggle, or a recording latched in hybrid mode: the second press ends it.
    if (d->state == State::Recording
        && (d->mode == ShortcutMode::Toggle || (d->mode == ShortcutMode::Hybrid && d->latched))) {
        stopNow();
        return;
    }

    // Outside Idle the press is ignored — never queued. Queuing would allow
    // two concurrent transcriptions, which is exactly what pressing the key
    // again during a transcription must not cause.
    if (d->state != State::Idle) {
        return;
    }

    startCycle(d->postProcessAlways, /*external=*/false);
}

void DictationStateMachine::startCycle(bool postProcess, bool external)
{
    if (d->state != State::Idle || d->shuttingDown) {
        return;
    }
    ++d->runId;
    d->pendingStop = false;
    d->captureLive = false;
    d->latched = false;
    d->noMinimum = external || d->mode == ShortcutMode::Toggle;
    d->postProcess = postProcess || d->postProcessAlways;
    d->holdTimer.start();

    setState(State::Recording);
    Q_EMIT startCaptureRequested(d->runId);
}

void DictationStateMachine::stopNow()
{
    if (d->state != State::Recording) {
        return;
    }
    d->releaseTimer->stop();
    d->noMinimum = true;
    beginStop();
}

void DictationStateMachine::startExternal(bool postProcess)
{
    if (d->releaseTimer->isActive()) {
        d->releaseTimer->stop();
    }
    startCycle(postProcess, /*external=*/true);
}

void DictationStateMachine::stopExternal() { stopNow(); }

void DictationStateMachine::toggleExternal(bool postProcess)
{
    if (d->state == State::Idle) {
        startExternal(postProcess);
    } else if (d->state == State::Recording) {
        stopNow();
    }
}

void DictationStateMachine::onPostProcessShortcutPressed()
{
    if (d->state == State::Idle && !d->shuttingDown && !d->releaseTimer->isActive()) {
        startCycle(/*postProcess=*/true, /*external=*/false);
        return;
    }
    onShortcutPressed();
}

void DictationStateMachine::onPostProcessShortcutReleased() { onShortcutReleased(); }

void DictationStateMachine::onShortcutReleased()
{
    if (d->state != State::Recording) {
        // Release without a matching recording (a bounce, or the cycle already
        // ended for another reason). Ignore it.
        return;
    }
    // Toggle: releasing does nothing. An already latched recording: same.
    if (d->mode == ShortcutMode::Toggle || d->latched || d->noMinimum) {
        return;
    }
    // Hybrid: releasing before the tap limit latches the recording until the
    // next press; releasing after ends it as in hold mode (with the minimum).
    if (d->mode == ShortcutMode::Hybrid) {
        const qint64 heldMs = d->holdTimer.isValid() ? d->holdTimer.elapsed() : 0;
        if (heldMs < d->hybridTapMs) {
            d->latched = true;
            return;
        }
    }

    if (d->releaseDebounceMs <= 0) {
        beginStop();
        return;
    }
    d->releaseTimer->start();
}

void DictationStateMachine::beginStop()
{
    if (d->state != State::Recording) {
        return;
    }

    // No minimum time (command line, toggle, latched recording): the user
    // asked for the end explicitly.
    const qint64 heldMs = d->noMinimum ? std::numeric_limits<qint64>::max()
                                       : (d->holdTimer.isValid() ? d->holdTimer.elapsed() : 0);

    if (!d->captureLive) {
        // The key was released before the device opened. A capture that has not
        // started cannot be stopped; the intent is recorded and
        // `onCaptureStarted()` carries it out as soon as there is something to
        // stop.
        d->pendingStop = true;
        if (heldMs < d->minimumHoldMs) {
            // Too short anyway: abort without waiting for the audio.
            Q_EMIT abortCaptureRequested(d->runId);
            finishAbort(AbortReason::TooShort,
                        i18n("Recording too short — hold the key while you speak."));
        }
        return;
    }

    if (heldMs < d->minimumHoldMs) {
        Q_EMIT abortCaptureRequested(d->runId);
        finishAbort(AbortReason::TooShort,
                    i18n("Recording too short — hold the key while you speak."));
        return;
    }

    setState(State::FinalizingAudio);
    Q_EMIT stopCaptureRequested(d->runId);
}

void DictationStateMachine::onCaptureStarted()
{
    if (d->state != State::Recording) {
        return;
    }
    d->captureLive = true;

    if (d->pendingStop) {
        d->pendingStop = false;
        beginStop();
    }
}

void DictationStateMachine::onCaptureFailed(const QString &message)
{
    if (d->state != State::Recording && d->state != State::FinalizingAudio) {
        return;
    }
    Q_EMIT abortCaptureRequested(d->runId);
    finishAbort(AbortReason::AudioError, message);
}

void DictationStateMachine::onCaptureFinalized(const QString &path, double audioSeconds)
{
    if (d->state != State::FinalizingAudio) {
        return;
    }

    if (path.isEmpty() || audioSeconds <= 0.0) {
        finishAbort(AbortReason::NoAudio,
                    i18n("No audio was captured. Check the microphone."));
        return;
    }

    if (d->shuttingDown) {
        finishAbort(AbortReason::ShuttingDown, QString());
        return;
    }

    d->capturedPath = path;
    if (d->analysisEnabled) {
        setState(State::Analyzing);
        Q_EMIT analysisRequested(d->runId, path);
        return;
    }

    setState(State::Transcribing);
    Q_EMIT transcriptionRequested(d->runId, path);
}

void DictationStateMachine::onAnalysisFinished(qint64 speechMs, const QString &audioPath)
{
    if (d->state != State::Analyzing) {
        return;
    }
    if (speechMs < d->minSpeechMs) {
        // With no speech nothing is sent: it saves quota and avoids the text
        // Whisper makes up in silence ("Legendas pela comunidade…").
        finishAbort(AbortReason::NoSpeech, i18n("No speech detected"));
        return;
    }
    setState(State::Transcribing);
    Q_EMIT transcriptionRequested(d->runId, audioPath.isEmpty() ? d->capturedPath : audioPath);
}

void DictationStateMachine::onAnalysisFailed()
{
    if (d->state != State::Analyzing) {
        return;
    }
    // Fail open: a broken VAD never prevents a dictation.
    setState(State::Transcribing);
    Q_EMIT transcriptionRequested(d->runId, d->capturedPath);
}

void DictationStateMachine::onTranscriptionRejectedAsNoSpeech()
{
    if (d->state != State::Transcribing) {
        return;
    }
    finishAbort(AbortReason::NoSpeech, i18n("No speech detected"));
}

void DictationStateMachine::onPostProcessFinished(const QString &text)
{
    if (d->state != State::PostProcessing) {
        return;
    }
    const QString final = text.trimmed().isEmpty() ? d->textBeforePostProcess : text;
    d->deliveredText = final;
    setState(State::Delivering);
    Q_EMIT deliveryRequested(d->runId, final);
}

void DictationStateMachine::onPostProcessFailed(const QString &)
{
    if (d->state != State::PostProcessing) {
        return;
    }
    // The transcribed text is never lost because of the refinement.
    d->deliveredText = d->textBeforePostProcess;
    setState(State::Delivering);
    Q_EMIT deliveryRequested(d->runId, d->textBeforePostProcess);
}

void DictationStateMachine::onTranscriptionSucceeded(const QString &text)
{
    if (d->state != State::Transcribing) {
        return;
    }

    if (text.trimmed().isEmpty()) {
        finishAbort(AbortReason::TranscriptionError,
                    i18n("Nothing was recognized in the audio."));
        return;
    }

    if (d->postProcess) {
        d->textBeforePostProcess = text;
        setState(State::PostProcessing);
        Q_EMIT postProcessRequested(d->runId, text);
        return;
    }

    d->deliveredText = text;
    setState(State::Delivering);
    Q_EMIT deliveryRequested(d->runId, text);
}

void DictationStateMachine::onTranscriptionFailed(const QString &message)
{
    if (d->state != State::Transcribing) {
        return;
    }
    finishAbort(AbortReason::TranscriptionError, message);
}

void DictationStateMachine::onDeliveryFinished(bool pasted)
{
    if (d->state != State::Delivering) {
        return;
    }
    const quint64 id = d->runId;
    const QString text = d->deliveredText;
    d->deliveredText.clear();
    d->latched = false;
    d->noMinimum = false;
    d->postProcess = false;
    d->textBeforePostProcess.clear();
    setState(State::Idle);
    Q_EMIT cycleCompleted(id, text, pasted);
}

void DictationStateMachine::onDeliveryFailed(const QString &message)
{
    if (d->state != State::Delivering) {
        return;
    }
    finishAbort(AbortReason::DeliveryError, message);
}

void DictationStateMachine::cancel()
{
    if (d->state == State::Idle) {
        return;
    }
    if (d->state == State::Delivering) {
        // The paste is already in flight and is short; letting it finish is
        // more predictable than interrupting it in the middle of a Ctrl+V.
        return;
    }
    d->releaseTimer->stop();
    abortStage(AbortReason::Cancelled);
}

void DictationStateMachine::requestShutdown()
{
    d->shuttingDown = true;
    d->releaseTimer->stop();
    if (d->state == State::Idle) {
        return;
    }
    abortStage(AbortReason::ShuttingDown);
}

void DictationStateMachine::abortStage(AbortReason reason)
{
    // The cycle ends BEFORE the stage in progress is cancelled. Whoever serves
    // the request may answer right away, inside the signal itself (LlmClient
    // calls the callback with "cancelled"; LocalProvider emits failed): if the
    // machine were still in the stage, that answer would count as an ordinary
    // failure and lead to delivering the text the user just cancelled (0.2
    // review finding; test cancelAnsweredSynchronouslyNeverDelivers).
    const State was = d->state;
    const quint64 id = d->runId;
    finishAbort(reason, QString());
    switch (was) {
    case State::Recording:
    case State::FinalizingAudio:
        Q_EMIT abortCaptureRequested(id);
        break;
    case State::Transcribing:
        Q_EMIT transcriptionCancelRequested(id);
        break;
    case State::Analyzing:
        Q_EMIT analysisCancelRequested(id);
        break;
    case State::PostProcessing:
        Q_EMIT postProcessCancelRequested(id);
        break;
    case State::Idle:
    case State::Delivering:
        break;
    }
}

void DictationStateMachine::finishAbort(AbortReason reason, const QString &message)
{
    const quint64 id = d->runId;
    d->pendingStop = false;
    d->captureLive = false;
    d->deliveredText.clear();
    d->latched = false;
    d->noMinimum = false;
    d->postProcess = false;
    d->textBeforePostProcess.clear();
    setState(State::Idle);
    Q_EMIT cycleAborted(id, reason, message);
}

} // namespace surr
