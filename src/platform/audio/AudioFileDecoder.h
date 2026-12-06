#pragma once

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

/**
 * Converts an audio or video file to 16 kHz mono WAV, writing to disk bit by
 * bit: an hour of audio never goes whole into memory (F9.1).
 *
 * First through `QAudioDecoder` (Qt's FFmpeg backend reads wav, mp3, m4a, ogg,
 * opus, flac and the audio track of mp4, mkv and webm). If it refuses the
 * file, plan B is `ffmpeg` in a separate process, with an argument list
 * (never a shell) and a deadline.
 */
class AudioFileDecoder : public QObject
{
    Q_OBJECT
public:
    explicit AudioFileDecoder(QObject *parent = nullptr);
    ~AudioFileDecoder() override;

    /// Plan B's deadline, per estimated minute of audio; generous default.
    static constexpr int kFfmpegTimeoutMs = 30 * 60'000;

    /// @p done(ok, technical error, duration in ms, via): via is "qt" or "ffmpeg".
    void decode(const QString &input, const QString &wavOutput,
                std::function<void(bool, const QString &, qint64, const QString &)> done);
    void cancel();
    /// For tests only: skips QAudioDecoder and goes straight to plan B.
    void setForceFfmpeg(bool force);

Q_SIGNALS:
    void progress(qint64 decodedMs, qint64 totalMs);

private:
    void runFfmpeg(const QString &input, const QString &wavOutput, const QString &why);

    struct Private;
    Private *d;
};

} // namespace surr
