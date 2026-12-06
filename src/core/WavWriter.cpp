#include "WavWriter.h"

#include <KLocalizedString>

#include <QFile>
#include <QFileDevice>
#include <QtEndian>

#include <limits>

namespace surr {

namespace {
constexpr int kHeaderSize = 44;

void appendLE32(QByteArray &out, quint32 value)
{
    char buf[4];
    qToLittleEndian(value, buf);
    out.append(buf, 4);
}

void appendLE16(QByteArray &out, quint16 value)
{
    char buf[2];
    qToLittleEndian(value, buf);
    out.append(buf, 2);
}
} // namespace

bool WavWriter::Format::isValid() const
{
    // 8 bits is not supported: WAV defines it as unsigned, and the rest of
    // the application works with signed PCM.
    const bool depthOk = bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32;
    return sampleRate > 0 && channels > 0 && channels <= 8 && depthOk;
}

struct WavWriter::Private {
    QFile file;
    Format format;
    qint64 dataBytes = 0;
    bool finalized = false;
    QString error;
};

WavWriter::WavWriter() : d(std::make_unique<Private>()) {}

WavWriter::~WavWriter()
{
    if (d->file.isOpen() && !d->finalized) {
        finalize();
    }
}

QByteArray WavWriter::buildHeader(const Format &format, quint32 dataSize)
{
    const quint16 channels = static_cast<quint16>(format.channels);
    const quint16 bits = static_cast<quint16>(format.bitsPerSample);
    const quint32 rate = static_cast<quint32>(format.sampleRate);
    const quint16 blockAlign = static_cast<quint16>(channels * (bits / 8));
    const quint32 byteRate = rate * blockAlign;

    QByteArray header;
    header.reserve(kHeaderSize);

    header.append("RIFF", 4);
    // RIFF size = everything after this field = 36 + data.
    appendLE32(header, 36u + dataSize);
    header.append("WAVE", 4);

    header.append("fmt ", 4);
    appendLE32(header, 16u);        // size of the fmt block (PCM)
    appendLE16(header, 1);          // WAVE_FORMAT_PCM
    appendLE16(header, channels);
    appendLE32(header, rate);
    appendLE32(header, byteRate);
    appendLE16(header, blockAlign);
    appendLE16(header, bits);

    header.append("data", 4);
    appendLE32(header, dataSize);

    Q_ASSERT(header.size() == kHeaderSize);
    return header;
}

bool WavWriter::open(const QString &path, const Format &format)
{
    if (!format.isValid()) {
        d->error = i18n("Invalid audio format for WAV.");
        return false;
    }
    if (d->file.isOpen()) {
        d->error = i18n("The file is already open.");
        return false;
    }

    d->file.setFileName(path);
    if (!d->file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        d->error = d->file.errorString();
        return false;
    }

    // The user's audio must not be readable by other accounts.
    d->file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    d->format = format;
    d->dataBytes = 0;
    d->finalized = false;
    d->error.clear();

    const QByteArray header = buildHeader(format, 0);
    if (d->file.write(header) != header.size()) {
        d->error = d->file.errorString();
        d->file.close();
        return false;
    }
    return true;
}

bool WavWriter::write(const char *data, qint64 size)
{
    if (!d->file.isOpen() || d->finalized) {
        d->error = i18n("Write to a closed WAV file.");
        return false;
    }
    if (size <= 0) {
        return true;
    }
    if (d->file.write(data, size) != size) {
        d->error = d->file.errorString();
        return false;
    }
    d->dataBytes += size;
    return true;
}

bool WavWriter::finalize()
{
    if (d->finalized) {
        return true;
    }
    if (!d->file.isOpen()) {
        d->error = i18n("Nothing to finalize.");
        return false;
    }

    d->finalized = true;

    // WAV uses unsigned 32-bit fields; above 4 GiB the header cannot describe
    // the file. Practically unreachable for a dictation, but silently
    // truncating would produce a corrupted file.
    bool ok = true;
    if (d->dataBytes > std::numeric_limits<quint32>::max()) {
        d->error = i18n("Recording too long for the WAV format.");
        ok = false;
    } else {
        const QByteArray header = buildHeader(d->format, static_cast<quint32>(d->dataBytes));
        if (!d->file.seek(0) || d->file.write(header) != header.size()) {
            d->error = d->file.errorString();
            ok = false;
        }
    }

    if (!d->file.flush()) {
        d->error = d->file.errorString();
        ok = false;
    }
    d->file.close();
    return ok;
}

void WavWriter::discard()
{
    if (d->file.isOpen()) {
        d->finalized = true;
        d->file.close();
    }
    if (!d->file.fileName().isEmpty()) {
        d->file.remove();
    }
    d->dataBytes = 0;
}

qint64 WavWriter::bytesWritten() const { return d->dataBytes; }

double WavWriter::durationSeconds() const
{
    const int frameSize = d->format.bytesPerFrame();
    if (frameSize <= 0 || d->format.sampleRate <= 0) {
        return 0.0;
    }
    return static_cast<double>(d->dataBytes) / frameSize / d->format.sampleRate;
}

QString WavWriter::path() const { return d->file.fileName(); }
QString WavWriter::errorString() const { return d->error; }
bool WavWriter::isOpen() const { return d->file.isOpen(); }

} // namespace surr
