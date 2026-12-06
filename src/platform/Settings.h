#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>

namespace surr {

/**
 * Non-secret configuration, in KConfig (`~/.config/surrrc`).
 *
 * API keys and the portal restore token do **not** go through here: KConfig
 * writes plain text. That is the `SecretStore`'s job.
 */
class Settings : public QObject
{
    Q_OBJECT
public:
    explicit Settings(QObject *parent = nullptr);
    ~Settings() override;

    // --- Transcription ---
    /// "local" (the Local mode) or the id of a cloud catalog provider
    /// (`TranscriptionProfiles`): "groq", "cepify", "openai"…
    QString provider() const;
    void setProvider(const QString &id);

    /// `Transcription/cloudProvider` (0.8): the cloud provider that comes back
    /// when switching from Local to Cloud. With Cloud active, it is `provider()` itself.
    QString cloudProvider() const;
    void setCloudProvider(const QString &id);
    /// Cloud model chosen for @p provider; with no choice, the catalog default.
    /// Groq stays in `Transcription/groqModel`.
    QString transcriptionModel(const QString &provider) const;
    void setTranscriptionModel(const QString &provider, const QString &model);
    /// Address typed for @p provider (only the custom ones use it). The own
    /// server stays in `Transcription/cepifyBaseUrl`.
    QString transcriptionBaseUrl(const QString &provider) const;
    void setTranscriptionBaseUrl(const QString &provider, const QString &url);

    QString groqModel() const;             ///< whisper-large-v3-turbo | whisper-large-v3
    void setGroqModel(const QString &model);

    /// ISO-639-1 ("pt"); empty = automatic detection. A new install starts
    /// with the desktop's language (0.10); an existing one keeps "pt".
    QString language() const;
    void setLanguage(const QString &code);

    QString cepifyBaseUrl() const;
    void setCepifyBaseUrl(const QString &url);

    QString hotwords() const;
    void setHotwords(const QString &value);

    /// TextReplacer rules, one per line ("a, b = C"); empty = none.
    QString replacements() const;
    void setReplacements(const QString &value);

    // --- Audio ---
    QString inputDeviceId() const;
    void setInputDeviceId(const QString &id);

    int minimumHoldMs() const;
    void setMinimumHoldMs(int ms);

    int maximumSeconds() const;
    void setMaximumSeconds(int seconds);

    // --- Shortcut ---
    QString preferredTrigger() const;
    void setPreferredTrigger(const QString &trigger);

    // --- Delivery ---
    bool autoPaste() const;
    void setAutoPaste(bool enabled);

    /// Ctrl+Shift+V instead of Ctrl+V (pasting in terminals).
    bool terminalPasteMode() const;
    void setTerminalPasteMode(bool enabled);

    int pasteDelayMs() const;
    void setPasteDelayMs(int ms);

    // --- Application ---
    bool onboardingDone() const;
    void setOnboardingDone(bool done);

    bool debugKeepAudio() const;
    void setDebugKeepAudio(bool keep);

    /// `App/interfaceLanguage`: system (default), en_US, pt_BR or es. See
    /// InterfaceLanguage.
    QString interfaceLanguage() const;
    void setInterfaceLanguage(const QString &code);

    /// Autostart XDG (`~/.config/autostart/<app-id>.desktop`).
    bool autostart() const;
    void setAutostart(bool enabled);


    // --- 0.2 (Appendix F.1 of the plan) ---
    /// `Local/model`: catalog identifier, or a standalone .gguf file name.
    QString localModel() const;
    void setLocalModel(const QString &value);
    /// `Local/accelerator`: auto, gpu ou cpu.
    QString localAccelerator() const;
    void setLocalAccelerator(const QString &value);
    /// `Local/gpuDevice`: GPU UUID; empty = automatic choice of the dedicated GPU.
    QString localGpuDevice() const;
    void setLocalGpuDevice(const QString &value);
    /// `Local/threads`: 0 = number of physical cores.
    int localThreads() const;
    void setLocalThreads(int value);
    /// `Local/unloadMinutes`: 0 = unload right after transcribing; −1 = never.
    int localUnloadMinutes() const;
    void setLocalUnloadMinutes(int value);
    /// `Vad/enabled`: silence filter before any service.
    bool vadEnabled() const;
    void setVadEnabled(bool value);
    /// `Vad/threshold`: minimum speech probability.
    double vadThreshold() const;
    void setVadThreshold(double value);
    /// `Vad/paddingMs`: margin kept before and after speech.
    int vadPaddingMs() const;
    void setVadPaddingMs(int value);
    /// `Vad/minSpeechMs`: total speech below this is "no speech".
    int vadMinSpeechMs() const;
    void setVadMinSpeechMs(int value);
    /// `Shortcut/mode`: hold, toggle ou hybrid.
    QString shortcutMode() const;
    void setShortcutMode(const QString &value);
    /// `Shortcut/hybridTapMs`: in hybrid mode, a tap shorter than this locks the recording.
    int hybridTapMs() const;
    void setHybridTapMs(int value);
    /// `Shortcut/postProcessShortcutEnabled`: registers the "dictate with post-processing" shortcut.
    bool postProcessShortcutEnabled() const;
    void setPostProcessShortcutEnabled(bool value);
    /// `Shortcut/cancelShortcutEnabled`: registers the "cancel" shortcut.
    bool cancelShortcutEnabled() const;
    void setCancelShortcutEnabled(bool value);
    /// `History/enabled`: stores every dictation.
    bool historyEnabled() const;
    void setHistoryEnabled(bool value);
    /// `History/keepAudio`: also stores the recording.
    bool historyKeepAudio() const;
    void setHistoryKeepAudio(bool value);
    /// `History/paused`: the tray's "Pause history".
    bool historyPaused() const;
    void setHistoryPaused(bool value);
    /// `History/textRetentionDays`: 0 = never delete.
    int historyTextRetentionDays() const;
    void setHistoryTextRetentionDays(int value);
    /// `History/audioRetentionDays`: 0 = never delete.
    int historyAudioRetentionDays() const;
    void setHistoryAudioRetentionDays(int value);
    /// `History/audioMaxMb`: 0 = no cap.
    int historyAudioMaxMb() const;
    void setHistoryAudioMaxMb(int value);
    /// `Text/customWords`: one word or phrase per line.
    QString customWords() const;
    void setCustomWords(const QString &value);
    /// `Text/customWordsThreshold`: threshold of the approximate correction.
    double customWordsThreshold() const;
    void setCustomWordsThreshold(double value);
    /// `Text/fillerRemoval`: removes hesitations.
    bool fillerRemoval() const;
    void setFillerRemoval(bool value);
    /// `Text/trailingSpace`: appends a space at the end.
    bool trailingSpace() const;
    void setTrailingSpace(bool value);
    /// `Text/hookEnabled`: enables the user hook.
    bool hookEnabled() const;
    void setHookEnabled(bool value);
    /// `Text/hookPath`: empty = ~/.config/surr/hooks/transcription.
    QString hookPath() const;
    void setHookPath(const QString &value);
    /// `PostProcess/enabled`: enables post-processing.
    bool postProcessEnabled() const;
    void setPostProcessEnabled(bool value);
    /// `PostProcess/always`: post-processes every dictation, with no shortcut.
    bool postProcessAlways() const;
    void setPostProcessAlways(bool value);
    /// `PostProcess/provider`: provider identifier; empty = none.
    QString postProcessProvider() const;
    void setPostProcessProvider(const QString &value);
    /// `PostProcess/prompt`: identifier of the prompt in use.
    QString postProcessPrompt() const;
    void setPostProcessPrompt(const QString &value);
    /// `PostProcess/timeoutSeconds`: total deadline of the call.
    int postProcessTimeoutSeconds() const;
    void setPostProcessTimeoutSeconds(int value);
    /// `PostProcess/minLengthRatio`: a response shorter than this (relative to the input) is rejected.
    double postProcessMinLengthRatio() const;
    void setPostProcessMinLengthRatio(double value);
    /// `PostProcess/maxLengthRatio`: a response longer than this (plus 200 characters) is rejected.
    double postProcessMaxLengthRatio() const;
    void setPostProcessMaxLengthRatio(double value);
    /// `Feedback/soundsEnabled`: start, end and error sounds.
    bool soundsEnabled() const;
    void setSoundsEnabled(bool value);
    /// `Feedback/volume`: from 0 to 1.
    double soundVolume() const;
    void setSoundVolume(double value);
    /// `Feedback/outputDevice`: output for the sounds; empty = the system default.
    QString soundOutputDevice() const;
    void setSoundOutputDevice(const QString &v);

    // --- Capsule (0.4) ---
    /// `Capsule/style`: capsule style (catalog id in
    /// src/qml/capsules/Styles.js). Unknown falls back to Classic.
    QString capsuleStyle() const;
    void setCapsuleStyle(const QString &v);
    /// `Capsule/color`: capsule color. Empty = the style's own; "system" = the
    /// Plasma accent color; "#rrggbb" = the chosen one.
    QString capsuleColor() const;
    void setCapsuleColor(const QString &v);
    /// `Capsule/size`: "small", "medium" or "large".
    QString capsuleSize() const;
    void setCapsuleSize(const QString &v);
    /// `Capsule/position`: "bottom" or "top": near which edge of the screen.
    QString capsulePosition() const;
    void setCapsulePosition(const QString &v);
    /// `Capsule/theme` (0.7): "auto" (follows the Plasma theme), "light" or
    /// "dark". Unknown becomes "auto" in QML.
    QString capsuleTheme() const;
    void setCapsuleTheme(const QString &v);

    // --- Update (0.9) ---
    /// `Updates/checkAutomatically`: looks for a new version every hour and notifies.
    /// Off, no connection and no notice; "Check now" still works.
    bool updateCheckAutomatically() const;
    void setUpdateCheckAutomatically(bool enabled);
    /// `Updates/skippedVersion`: the version the user asked not to be notified about.
    QString updateSkippedVersion() const;
    void setUpdateSkippedVersion(const QString &version);
    /// `Updates/notifiedVersion` and `Updates/notifiedAt`: the last notice. The
    /// same version notifies at most twice a day (`UpdatePolicy`).
    QString updateNotifiedVersion() const;
    void setUpdateNotifiedVersion(const QString &version);
    QDateTime updateNotifiedAt() const;
    void setUpdateNotifiedAt(const QDateTime &when);

    /// Group `PostProcess.<provider>`: address and model chosen for each
    /// provider. Empty = the profile's.
    QString postProcessBaseUrl(const QString &provider) const;
    void setPostProcessBaseUrl(const QString &provider, const QString &url);
    QString postProcessModel(const QString &provider) const;
    void setPostProcessModel(const QString &provider, const QString &model);
    /// User prompts, in `Prompt.<id>` groups (`name`, `text`).
    QStringList userPromptIds() const;
    QString userPromptName(const QString &id) const;
    QString userPromptText(const QString &id) const;
    void setUserPrompt(const QString &id, const QString &name, const QString &text);
    void removeUserPrompt(const QString &id);

    void save();

    /// Re-reads the file from disk, discarding what was in memory.
    ///
    /// KConfig does not notice on its own that another process wrote. The
    /// daemon needs this when the settings window applies; without the
    /// reparse, it would keep the values read at startup until the next boot.
    void reload();

Q_SIGNALS:
    void changed();

private:
    struct Private;
    Private *d;
};

} // namespace surr
