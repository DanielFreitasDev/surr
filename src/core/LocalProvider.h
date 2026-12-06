#pragma once

#include "ITranscriptionProvider.h"

#include <QStringList>

#include <functional>

namespace surr {

class EngineClient;

/**
 * The "Local (this computer)" service: transcribes with `surr-engine`.
 *
 * Rules that come from the 0.2 plan (D2, D4, F4.5, F4.6):
 *
 *  - **Preload:** `preload()` is called when the key is pressed, and the model
 *    loads while the user speaks. By the time the key is released the model is
 *    already ready (loading the Turbo takes ~0.7 s; speech, seconds).
 *  - **Fallback to the CPU:** if the engine dies on the GPU in the middle of a
 *    transcription (driver), the same audio is redone on the CPU and the
 *    result comes out with a notice. The next load tries the GPU again.
 *  - **Idle unloading:** after `unloadMinutes` without use, the engine is shut
 *    down (the only guaranteed way to give the VRAM back). 0 = right after
 *    transcribing; −1 = never. Never during recording or transcription.
 *  - **Timeouts:** load 180 s; transcribe max(60 s, 10 × duration) on the GPU
 *    and max(300 s, 20 × duration) on the CPU.
 *  - Messages are translatable, chosen by the engine's error code; the
 *    technical text goes only to the log, and never the dictated text.
 */
class LocalProvider : public ITranscriptionProvider
{
    Q_OBJECT
public:
    static constexpr const char *kId = "local";

    explicit LocalProvider(QObject *parent = nullptr);
    ~LocalProvider() override;

    QString id() const override;
    QString displayName() const override;
    bool isConfigured() const override;
    qint64 maxUploadBytes() const override;
    bool isBusy() const override;
    void transcribe(const QString &wavPath, const Options &options) override;
    void cancel() override;

    void setEnginePath(const QString &path);
    void setModel(const QString &id, const QString &path);
    QString modelId() const;
    /// `auto`, `gpu` or `cpu`.
    void setAccelerator(const QString &accelerator);
    void setGpuDevice(const QString &uuid);
    void setThreads(int threads);
    void setUnloadMinutes(int minutes);
    /// Words that go to the model when it accepts a vocabulary.
    void setVocabulary(const QStringList &terms);

    /// Starts loading the model, if it is not loaded yet.
    void preload();
    /// Shuts the engine down now (gives the VRAM back).
    void unload();
    bool isLoaded() const;
    /// The dictation cycle started or ended: holds off the idle unloading.
    void setCycleActive(bool active);

    /// Transcription timeout for @p audioMs of audio (public for the tests).
    static int transcribeTimeoutMs(qint64 audioMs, bool onGpu);

Q_SIGNALS:
    /// The model loaded (`true`) or was unloaded (`false`). @p backend is what
    /// transcribe.cpp reported (e.g. "Vulkan1", "CPU").
    void loadedChanged(bool loaded, const QString &backend);

private:
    void startTranscription();
    void ensureLoaded(std::function<void(bool ok, const QString &code)> then);
    void finishFailure(const QString &code, const QString &technical);
    void armIdleTimer();
    QStringList engineArguments(bool forceCpu) const;

    struct Private;
    Private *d;
};

} // namespace surr
