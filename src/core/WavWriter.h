#pragma once

#include <QByteArray>
#include <QString>
#include <memory>

class QIODevice;

namespace surr {

/**
 * Writes a valid PCM WAV incrementally.
 *
 * The RIFF header carries two size fields that are only known at the end.
 * `open()` writes a provisional header, `write()` appends samples and
 * `finalize()` goes back to the start and fixes the sizes. If the process dies
 * before `finalize()`, the file is left with zeroed sizes — which is why
 * `finalize()` is also called on the error path.
 */
class WavWriter
{
public:
    struct Format {
        int sampleRate = 16000;
        int channels = 1;
        int bitsPerSample = 16;

        bool isValid() const;
        int bytesPerFrame() const { return channels * (bitsPerSample / 8); }
    };

    WavWriter();
    ~WavWriter();

    WavWriter(const WavWriter &) = delete;
    WavWriter &operator=(const WavWriter &) = delete;

    /// Creates @p path with 0600 permissions and writes the provisional header.
    bool open(const QString &path, const Format &format);

    /// Appends PCM samples already in the format declared in `open()`.
    bool write(const char *data, qint64 size);
    bool write(const QByteArray &data) { return write(data.constData(), data.size()); }

    /// Fixes the sizes in the header and closes. Idempotent.
    bool finalize();

    /// Removes the file, closing it first if needed.
    void discard();

    qint64 bytesWritten() const;
    double durationSeconds() const;
    QString path() const;
    QString errorString() const;
    bool isOpen() const;

    /// 44-byte header for @p dataSize bytes of samples. Exposed for tests.
    static QByteArray buildHeader(const Format &format, quint32 dataSize);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace surr
