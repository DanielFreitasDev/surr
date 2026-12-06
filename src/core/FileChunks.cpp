#include "FileChunks.h"

#include "WavWriter.h"

#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace surr::FileChunks {

namespace {
constexpr qint64 kHeader = 44;
constexpr qint64 kBytesPerMs = 32; // 16 kHz × 16 bits × mono
/// Silence from which the chunk closes even before the target: joining speech
/// separated by a minute of nothing would only waste upload. With 3 s, normal
/// speech pauses (breathing, thinking) chopped a file into 5 s chunks
/// (measured in the `mediadecode` test); 10 s is already real silence.
constexpr qint64 kLongGapMs = 10'000;
} // namespace

QList<Chunk> plan(const QList<QPair<qint64, qint64>> &speech, qint64 targetMs, qint64 maxMs)
{
    QList<Chunk> out;
    Chunk cur{-1, -1};
    auto flush = [&] {
        if (cur.startMs >= 0) {
            out.append(cur);
        }
        cur = {-1, -1};
    };
    for (const auto &[s, e] : speech) {
        if (e <= s) {
            continue;
        }
        if (cur.startMs >= 0) {
            const qint64 gap = s - cur.endMs;
            const qint64 merged = e - cur.startMs;
            // Fits under the ceiling and has not reached the target yet (and
            // the pause is not long): join. Otherwise, cut here, at the pause.
            if (merged <= maxMs && (cur.endMs - cur.startMs) < targetMs && gap < kLongGapMs) {
                cur.endMs = e;
                continue;
            }
            flush();
        }
        // A segment longer than the ceiling becomes chunks of the ceiling size.
        qint64 from = s;
        while (e - from > maxMs) {
            out.append({from, from + maxMs});
            from += maxMs;
        }
        cur = {from, e};
    }
    flush();
    return out;
}

qint64 wavDurationMs(const QString &path)
{
    const qint64 size = QFileInfo(path).size();
    return size > kHeader ? (size - kHeader) / kBytesPerMs : 0;
}

bool sliceWav(const QString &input, const QString &output, qint64 startMs, qint64 endMs, QString *error)
{
    QFile in(input);
    if (!in.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("could not open the WAV");
        }
        return false;
    }
    const qint64 total = (in.size() - kHeader) / kBytesPerMs;
    startMs = qBound<qint64>(0, startMs, total);
    endMs = qBound<qint64>(startMs, endMs, total);
    WavWriter w;
    if (!w.open(output, WavWriter::Format{})) {
        if (error) {
            *error = w.errorString();
        }
        return false;
    }
    in.seek(kHeader + startMs * kBytesPerMs);
    qint64 left = (endMs - startMs) * kBytesPerMs;
    while (left > 0) {
        const QByteArray chunk = in.read(qMin<qint64>(left, 1 << 20));
        if (chunk.isEmpty()) {
            break;
        }
        w.write(chunk);
        left -= chunk.size();
    }
    return w.finalize();
}

QList<TranscriptionSegment> merge(const QList<QPair<Chunk, TranscriptionResult>> &parts)
{
    QList<TranscriptionSegment> out;
    for (const auto &[chunk, result] : parts) {
        if (result.segments.isEmpty()) {
            if (!result.text.trimmed().isEmpty()) {
                out.append({chunk.startMs, chunk.endMs, result.text.trimmed()});
            }
            continue;
        }
        for (const TranscriptionSegment &s : result.segments) {
            if (s.text.trimmed().isEmpty()) {
                continue;
            }
            out.append({chunk.startMs + s.startMs, chunk.startMs + s.endMs, s.text.trimmed()});
        }
    }
    return out;
}

QString timestamp(qint64 ms, QChar decimal)
{
    ms = qMax<qint64>(0, ms);
    return QStringLiteral("%1:%2:%3%4%5")
        .arg(ms / 3'600'000, 2, 10, QLatin1Char('0'))
        .arg((ms / 60'000) % 60, 2, 10, QLatin1Char('0'))
        .arg((ms / 1000) % 60, 2, 10, QLatin1Char('0'))
        .arg(decimal)
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}

QString toTxt(const QString &text) { return text.trimmed() + QLatin1Char('\n'); }

QString toMarkdown(const QString &title, const QList<TranscriptionSegment> &segments, const QString &text)
{
    QString out = QStringLiteral("# %1\n\n").arg(title);
    if (segments.isEmpty()) {
        return out + text.trimmed() + QLatin1Char('\n');
    }
    for (const TranscriptionSegment &s : segments) {
        out += QStringLiteral("**[%1]** %2\n\n").arg(timestamp(s.startMs, QLatin1Char('.')).left(8), s.text);
    }
    return out;
}

QString toSrt(const QList<TranscriptionSegment> &segments)
{
    QString out;
    int n = 1;
    for (const TranscriptionSegment &s : segments) {
        out += QStringLiteral("%1\n%2 --> %3\n%4\n\n")
                   .arg(n++)
                   .arg(timestamp(s.startMs, QLatin1Char(',')), timestamp(qMax(s.endMs, s.startMs + 1), QLatin1Char(',')), s.text);
    }
    return out;
}

QString toVtt(const QList<TranscriptionSegment> &segments)
{
    QString out = QStringLiteral("WEBVTT\n\n");
    for (const TranscriptionSegment &s : segments) {
        out += QStringLiteral("%1 --> %2\n%3\n\n")
                   .arg(timestamp(s.startMs, QLatin1Char('.')), timestamp(qMax(s.endMs, s.startMs + 1), QLatin1Char('.')), s.text);
    }
    return out;
}

QList<QPair<qint64, qint64>> pad(const QList<QPair<qint64, qint64>> &speech, qint64 padMs, qint64 durationMs)
{
    QList<QPair<qint64, qint64>> out;
    out.reserve(speech.size());
    for (int i = 0; i < speech.size(); ++i) {
        qint64 start = qMax<qint64>(0, speech[i].first - padMs);
        qint64 end = qMin(durationMs, speech[i].second + padMs);
        if (i > 0 && start < out.last().second) {
            const qint64 middle = (speech[i - 1].second + speech[i].first) / 2;
            out.last().second = qMax(speech[i - 1].second, middle);
            start = qMin(speech[i].first, middle);
        }
        out.append({start, end});
    }
    return out;
}

} // namespace surr::FileChunks
