#pragma once

#include "TranscriptionResult.h"

#include <QList>
#include <QPair>
#include <QString>

namespace surr {

/// A chunk of a long file, in milliseconds of the original file.
struct Chunk {
    qint64 startMs = 0;
    qint64 endMs = 0;
};

/**
 * File transcription (F9.2 and Appendix F.8 of the 0.2 plan): the chunk plan,
 * the WAV slicing and the output formats. All pure, testable without real
 * audio.
 */
namespace FileChunks {

/**
 * Groups the speech segments (from the VAD) into chunks with a target of
 * @p targetMs and a ceiling of @p maxMs, always cutting at a pause between
 * segments. Long silence between segments is left out (it goes to no
 * service). A speech segment longer than the ceiling becomes chunks of the
 * ceiling size (the VAD already cuts long speech at the longest pause, so
 * this is rare).
 */
QList<Chunk> plan(const QList<QPair<qint64, qint64>> &speech, qint64 targetMs = 30'000, qint64 maxMs = 40'000);
/// Margin of @p padMs at the ends of each speech segment, never going below 0
/// or past @p durationMs and **without overlapping** neighboring segments:
/// when the margins would cross, both cut in the middle of the pause (otherwise
/// the boundary word came out twice — 0.2 review).
QList<QPair<qint64, qint64>> pad(const QList<QPair<qint64, qint64>> &speech, qint64 padMs, qint64 durationMs);

/// Copies [startMs, endMs) of a 16 kHz mono 16-bit WAV to another one (0600).
bool sliceWav(const QString &input, const QString &output, qint64 startMs, qint64 endMs, QString *error = nullptr);
/// Duration of a 16 kHz mono 16-bit WAV, from its size.
qint64 wavDurationMs(const QString &path);

/// Joins the chunk results: text with a space between them and timestamps
/// offset by the start of each chunk. A chunk without timestamps becomes a
/// single segment, the size of the chunk.
QList<TranscriptionSegment> merge(const QList<QPair<Chunk, TranscriptionResult>> &parts);

QString toTxt(const QString &text);
QString toMarkdown(const QString &title, const QList<TranscriptionSegment> &segments, const QString &text);
QString toSrt(const QList<TranscriptionSegment> &segments);
QString toVtt(const QList<TranscriptionSegment> &segments);
/// Formats 3723456 ms as "01:02:03,456" (SRT) or "01:02:03.456" (VTT).
QString timestamp(qint64 ms, QChar decimal);

} // namespace FileChunks
} // namespace surr
