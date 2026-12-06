#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace surr {

/**
 * Start, end and error sounds, synthesized right here (sine waves with
 * an envelope): no third-party files, no license to ship along.
 *
 * The start sound plays while the microphone is already opening; to keep it
 * out of the recording, whoever records mutes what arrives until
 * `startSoundGuardMs()` after playing (see AudioRecorder::muteUntil).
 */
class FeedbackSounds : public QObject
{
    Q_OBJECT
public:
    enum class Kind { Start, Stop, Error };

    explicit FeedbackSounds(QObject *parent = nullptr);
    ~FeedbackSounds() override;

    void setEnabled(bool enabled);
    bool isEnabled() const;
    /// 0 to 1.
    void setVolume(double volume);
    /// Output (`QAudioDevice::id()`); empty = the system default.
    void setOutputDevice(const QString &id);

    void play(Kind kind);

    /// 16-bit PCM, mono, 48 kHz, with the volume already applied.
    static QByteArray synthesize(Kind kind, double volume);
    static constexpr int kSampleRate = 48'000;
    /// Duration of the sound, in ms.
    static int durationMs(Kind kind);
    /// How long to mute the recording after playing the start sound: the
    /// duration plus the output latency and the capture latency (measured; see
    /// the e2e test).
    static int startSoundGuardMs();

private:
    struct Private;
    Private *d;
};

} // namespace surr
