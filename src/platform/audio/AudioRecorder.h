#pragma once

#include <QObject>
#include <QString>

namespace surr {

class AudioEngine;

/**
 * Facade of the recorder on the main thread.
 *
 * Owns the audio thread and the `AudioEngine`. Every call goes in queued and
 * every result comes back through a signal: the UI never touches the
 * `QAudioSource`, and finalizing the WAV does not block the interface drawing.
 */
class AudioRecorder : public QObject
{
    Q_OBJECT
public:
    explicit AudioRecorder(QObject *parent = nullptr);
    ~AudioRecorder() override;

    /// Device identifier (`QAudioDevice::id()`); empty = default.
    void setDeviceId(const QString &id);
    QString deviceId() const;

    /// Lists the available microphones as (id, readable name) pairs.
    static QList<QPair<QString, QString>> availableInputs();

    /**
     * Chooses Qt's audio backend. It must run before the
     * QCoreApplication/QApplication is created: Qt reads the variable once, at startup.
     */
    static void selectAudioBackend();

    void start(quint64 runId);
    /// Mutes capture until @p epochMs (see AudioEngine::muteUntil). Call it
    /// right after start(): the order of the calls on the audio thread is the
    /// same.
    void muteUntil(qint64 epochMs);
    void stop(quint64 runId);
    void abort(quint64 runId);

    /// Path of the current cycle's WAV (temporary, 0600).
    QString currentPath() const;

Q_SIGNALS:
    void captureStarted(quint64 runId);
    void captureFailed(quint64 runId, const QString &message);
    void captureFinished(quint64 runId, const QString &path, double seconds);
    void levelChanged(float level);

private:
    struct Private;
    Private *d;
};

} // namespace surr
