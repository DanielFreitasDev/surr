#include "FileChunks.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/// The chunk plan, the merging of timestamps and the output formats.
class FileChunksTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void groupsSpeechNearTargetCuttingAtPauses();
    void neverExceedsMax();
    void longSilenceClosesTheChunk();
    void mergeOffsetsTimestamps();
    void outputFormats();
    void sliceKeepsTheRightBytes();
    void paddingNeverOverlapsNeighbours();
};

void FileChunksTest::groupsSpeechNearTargetCuttingAtPauses()
{
    // 8 s utterances separated by 1 s pauses: they are joined until the target is passed.
    QList<QPair<qint64, qint64>> speech;
    for (qint64 s = 0; s < 90'000; s += 9'000) {
        speech.append({s, s + 8'000});
    }
    const QList<Chunk> chunks = FileChunks::plan(speech, 30'000, 40'000);
    QVERIFY(chunks.size() >= 2);
    for (const Chunk &c : chunks) {
        QVERIFY(c.endMs - c.startMs <= 40'000);
        // Every cut falls on a pause: the start and the end are speech edges.
        bool startOk = false, endOk = false;
        for (const auto &[s, e] : speech) {
            startOk = startOk || s == c.startMs;
            endOk = endOk || e == c.endMs;
        }
        QVERIFY(startOk && endOk);
    }
    QCOMPARE(chunks.first().startMs, 0);
    QCOMPARE(chunks.last().endMs, speech.last().second);
}

void FileChunksTest::neverExceedsMax()
{
    const QList<Chunk> chunks = FileChunks::plan({{0, 100'000}}, 30'000, 40'000);
    QCOMPARE(chunks.size(), 3);
    QCOMPARE(chunks[0].endMs - chunks[0].startMs, 40'000);
    QCOMPARE(chunks[2].endMs, 100'000);
}

void FileChunksTest::longSilenceClosesTheChunk()
{
    const QList<Chunk> chunks = FileChunks::plan({{0, 5'000}, {60'000, 65'000}}, 30'000, 40'000);
    QCOMPARE(chunks.size(), 2); // a minute of silence does not go along
    QCOMPARE(chunks[1].startMs, 60'000);
}

void FileChunksTest::mergeOffsetsTimestamps()
{
    TranscriptionResult a;
    a.text = QStringLiteral("um dois");
    a.segments = {{0, 1000, QStringLiteral("um")}, {1000, 2000, QStringLiteral("dois")}};
    TranscriptionResult b;
    b.text = QStringLiteral("três"); // cloud: no timestamps
    const auto merged = FileChunks::merge({{{10'000, 12'000}, a}, {{30'000, 35'000}, b}});
    QCOMPARE(merged.size(), 3);
    QCOMPARE(merged[1].startMs, 11'000);
    QCOMPARE(merged[2].startMs, 30'000);
    QCOMPARE(merged[2].endMs, 35'000);
    QCOMPARE(merged[2].text, QStringLiteral("três"));
}

void FileChunksTest::outputFormats()
{
    const QList<TranscriptionSegment> segs{{0, 1500, QStringLiteral("Olá.")}, {3'723'456, 3'725'000, QStringLiteral("Fim.")}};
    QCOMPARE(FileChunks::timestamp(3'723'456, QLatin1Char(',')), QStringLiteral("01:02:03,456"));
    QCOMPARE(FileChunks::toSrt(segs), QStringLiteral("1\n00:00:00,000 --> 00:00:01,500\nOlá.\n\n2\n01:02:03,456 --> 01:02:05,000\nFim.\n\n"));
    QCOMPARE(FileChunks::toVtt(segs), QStringLiteral("WEBVTT\n\n00:00:00.000 --> 00:00:01.500\nOlá.\n\n01:02:03.456 --> 01:02:05.000\nFim.\n\n"));
    QCOMPARE(FileChunks::toTxt(QStringLiteral(" texto ")), QStringLiteral("texto\n"));
    QCOMPARE(FileChunks::toMarkdown(QStringLiteral("meeting.mp3"), segs, QString()),
             QStringLiteral("# meeting.mp3\n\n**[00:00:00]** Olá.\n\n**[01:02:03]** Fim.\n\n"));
    QCOMPARE(FileChunks::toMarkdown(QStringLiteral("x"), {}, QStringLiteral("só texto")), QStringLiteral("# x\n\nsó texto\n"));
}

void FileChunksTest::sliceKeepsTheRightBytes()
{
    QTemporaryDir dir;
    const QString in = QStringLiteral(SURR_FIXTURES "/audio/fleurs-ptbr-1.wav");
    const QString out = dir.filePath(QStringLiteral("slice.wav"));
    QVERIFY(FileChunks::sliceWav(in, out, 1000, 3000));
    QCOMPARE(FileChunks::wavDurationMs(out), 2000);
    QFile a(in), b(out);
    QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
    a.seek(44 + 1000 * 32);
    b.seek(44);
    QCOMPARE(b.read(64000), a.read(64000));
    QCOMPARE(b.permissions() & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());
}

void FileChunksTest::paddingNeverOverlapsNeighbours()
{
    // A 200 ms pause between two stretches: with 300 ms of padding on each
    // side they would cross; they cut in the middle of the pause.
    const auto p = FileChunks::pad({{1000, 2000}, {2200, 3000}, {9000, 9500}}, 300, 9600);
    QCOMPARE(p.size(), 3);
    QCOMPARE(p[0], (QPair<qint64, qint64>{700, 2100}));
    QCOMPARE(p[1], (QPair<qint64, qint64>{2100, 3300}));
    QCOMPARE(p[2], (QPair<qint64, qint64>{8700, 9600})); // capped at the end of the file
    for (int i = 1; i < p.size(); ++i) {
        QVERIFY(p[i].first >= p[i - 1].second);
    }
    // Wide pause: full padding on both sides; the start is capped at zero.
    const auto q = FileChunks::pad({{100, 500}, {5000, 6000}}, 300, 10000);
    QCOMPARE(q[0], (QPair<qint64, qint64>{0, 800}));
    QCOMPARE(q[1], (QPair<qint64, qint64>{4700, 6300}));
}

QTEST_GUILESS_MAIN(FileChunksTest)
#include "FileChunksTest.moc"
