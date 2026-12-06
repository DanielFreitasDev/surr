#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>

class QTimer;

namespace surr {

/**
 * State machine of the dictation cycle.
 *
 * It knows nothing about audio, network or UI: it receives events and emits
 * orders. That makes it testable without a graphical session, which is where
 * fast press/release races are hard to reproduce by hand.
 *
 *   Idle → Recording → FinalizingAudio → Transcribing → Delivering → Idle
 *
 * There is no persistent error state: every failure goes back to `Idle` and is
 * reported through `cycleAborted()`. That is what makes the error truly
 * recoverable — right after a failure the key responds again, with no
 * confirmation needed.
 *
 * Invariants the design guarantees:
 *  - There are never two transcriptions in flight: `Activated` outside `Idle`
 *    is ignored.
 *  - Releasing the key ends at most one recording, thanks to `runId`.
 *  - Releasing before the microphone opens does not lose the event
 *    (`pendingStop`).
 *  - Keyboard auto-repeat does not get in here: the caller does not listen to
 *    KWin's repeat signal, and a repeated `pressed()` outside `Idle` is
 *    harmless.
 */
class DictationStateMachine : public QObject
{
    Q_OBJECT
public:
    enum class State {
        Idle,
        Recording,
        FinalizingAudio,
        Transcribing,
        Delivering,
        // 0.2 — always at the end. Both stages are optional: with them turned
        // off the machine never goes through here.
        Analyzing,      ///< VAD measuring the speech in the closed WAV.
        PostProcessing, ///< LLM refining the text.
    };
    Q_ENUM(State)

    /// How the key drives the recording (Appendix F.4 of the 0.2 plan).
    enum class ShortcutMode {
        Hold,   ///< press starts, release ends (the usual)
        Toggle, ///< press starts, pressing again ends
        Hybrid, ///< a short tap latches the recording; holding records while held
    };
    Q_ENUM(ShortcutMode)

    /// Why a cycle ended without delivering text.
    enum class AbortReason {
        TooShort,       ///< Key held for less than the minimum.
        NoAudio,        ///< Key held, but no samples arrived.
        AudioError,
        TranscriptionError,
        DeliveryError,
        Cancelled,
        ShuttingDown,
        NoSpeech,       ///< 0.2: the VAD (or the text guard) found no speech.
    };
    Q_ENUM(AbortReason)

    explicit DictationStateMachine(QObject *parent = nullptr);
    ~DictationStateMachine() override;

    State state() const;
    bool isBusy() const { return state() != State::Idle; }

    /// Minimum time the key must be held for a dictation to count. Default 450 ms.
    void setMinimumHoldMs(int ms);
    int minimumHoldMs() const;

    /**
     * Window in which a `pressed()` cancels a just-arrived `released()`.
     * Default 60 ms. The tests use 0 to run without waiting.
     */
    void setReleaseDebounceMs(int ms);
    int releaseDebounceMs() const;

    /// Identifier of the current cycle; increments on every recording started.
    quint64 runId() const;

    // --- 0.2 ---
    void setShortcutMode(ShortcutMode mode);
    ShortcutMode shortcutMode() const;
    /// In hybrid mode, releasing before this latches the recording. Default 300 ms.
    void setHybridTapMs(int ms);
    /// Enables the analysis (VAD) stage between capture and transcription.
    void setAnalysisEnabled(bool enabled);
    bool analysisEnabled() const;
    /// Total speech below this is "no speech". Default 250 ms.
    void setMinSpeechMs(int ms);
    /// Enables post-processing for every cycle ("always"). The shortcut and the
    /// command line ask per cycle, with `startExternal(true)` and the like.
    void setPostProcessAlways(bool always);
    /// Will the current cycle go through post-processing?
    bool postProcessThisCycle() const;

public Q_SLOTS:
    // --- Events from the global shortcut ---
    void onShortcutPressed();
    void onShortcutReleased();

    // --- Events from the recorder ---
    /// The device opened and samples started arriving.
    void onCaptureStarted();
    void onCaptureFailed(const QString &message);
    /// The recording was closed; @p path is the finished WAV.
    void onCaptureFinalized(const QString &path, double audioSeconds);

    // --- Events from the transcription ---
    void onTranscriptionSucceeded(const QString &text);
    void onTranscriptionFailed(const QString &message);

    // --- Events from the delivery ---
    void onDeliveryFinished(bool pasted);
    void onDeliveryFailed(const QString &message);

    // --- External events ---
    void cancel();          ///< Esc, or the user asked to abort.
    void requestShutdown(); ///< The application is quitting.

    // --- 0.2: analysis (VAD) ---
    /// The analysis measured @p speechMs of speech; @p audioPath is the WAV to
    /// transcribe (the trimmed one, or empty to use the original).
    void onAnalysisFinished(qint64 speechMs, const QString &audioPath);
    /// The VAD failed: carry on with the whole audio (fail open).
    void onAnalysisFailed();

    // --- 0.2: text ---
    /// The text guard concluded the transcription is made up (vocabulary echo,
    /// ghost phrase): the cycle ends as "no speech".
    void onTranscriptionRejectedAsNoSpeech();
    void onPostProcessFinished(const QString &text);
    /// Post-processing failed: deliver the previous text.
    void onPostProcessFailed(const QString &message);

    // --- 0.2: external control (command line, D-Bus, extra shortcuts) ---
    /// Starts a dictation, as if the key were pressed. No minimum time.
    void startExternal(bool postProcess);
    /// Ends the dictation in progress, as if the key were released.
    void stopExternal();
    /// Starts if idle; ends if recording; otherwise, nothing.
    void toggleExternal(bool postProcess);
    /// The "dictate with post-processing" shortcut was pressed or released.
    void onPostProcessShortcutPressed();
    void onPostProcessShortcutReleased();

Q_SIGNALS:
    /// Open the microphone and start capturing.
    void startCaptureRequested(quint64 runId);
    /// Close the capture and finalize the WAV.
    void stopCaptureRequested(quint64 runId);
    /// Discard the capture without transcribing (too short, cancelled).
    void abortCaptureRequested(quint64 runId);
    /// Send @p wavPath to the selected provider.
    void transcriptionRequested(quint64 runId, const QString &wavPath);
    /// Cancel the in-flight request.
    void transcriptionCancelRequested(quint64 runId);
    /// Copy and paste @p text.
    void deliveryRequested(quint64 runId, const QString &text);
    // --- 0.2 ---
    /// Run the VAD on @p wavPath.
    void analysisRequested(quint64 runId, const QString &wavPath);
    void analysisCancelRequested(quint64 runId);
    /// Refine @p text with the LLM.
    void postProcessRequested(quint64 runId, const QString &text);
    void postProcessCancelRequested(quint64 runId);

    void stateChanged(surr::DictationStateMachine::State state);
    /// Cycle completed successfully.
    void cycleCompleted(quint64 runId, const QString &text, bool pasted);
    /// Cycle ended without delivering text.
    void cycleAborted(quint64 runId, surr::DictationStateMachine::AbortReason reason,
                      const QString &message);

private:
    void setState(State next);
    void beginStop();
    void startCycle(bool postProcess, bool external);
    void stopNow();
    void abortStage(AbortReason reason);
    void finishAbort(AbortReason reason, const QString &message);

    struct Private;
    Private *d;
};

} // namespace surr
