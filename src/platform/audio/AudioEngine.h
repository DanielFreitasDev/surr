#pragma once

#include "PcmConverter.h"
#include "WavWriter.h"

#include <QAudioDevice>
#include <QObject>
#include <memory>

class QAudioSource;
class QIODevice;
class QTimer;

namespace surr {

/**
 * Microphone capture. Lives entirely on the audio thread.
 *
 * `QAudioSource` is not safe across threads: it is constructed, started, read,
 * stopped and destroyed only here. Outside callers use `AudioRecorder`, which
 * queues the calls.
 */
class AudioEngine : public QObject
{
    Q_OBJECT
public:
    explicit AudioEngine(QObject *parent = nullptr);
    ~AudioEngine() override;

public Q_SLOTS:
    /// An empty @p deviceId uses the system's default microphone.
    void start(quint64 runId, const QString &deviceId, const QString &wavPath);
    /// Zeroes whatever arrives from the microphone until @p epochMs (wall
    /// clock, ms): the start sound playing on the speaker does not enter the recording.
    Q_INVOKABLE void muteUntil(qint64 epochMs);
    void stop(quint64 runId);
    /// Ends and deletes the file; used when the dictation is discarded.
    void abort(quint64 runId);

Q_SIGNALS:
    /// The first samples arrived. Only here is the capture really alive: the
    /// device takes ~140 ms to the first byte, and saying "recording" before
    /// that would make the user speak over silence.
    void captureStarted(quint64 runId);
    void captureFailed(quint64 runId, const QString &message);
    void captureFinished(quint64 runId, const QString &path, double seconds);
    /// Peak of the interval, 0..1 already on a perceptual scale.
    void levelChanged(float level);

private Q_SLOTS:
    void onReadyRead();
    void onStateChanged();
    void emitLevel();

private:
    void teardown();
    void markLive();
    void fail(const QString &message);

    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace surr
