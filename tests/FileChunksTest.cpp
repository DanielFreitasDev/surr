#include "FileChunks.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/// O plano de pedaços, a junção das marcas de tempo e os formatos de saída.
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
};

void FileChunksTest::groupsSpeechNearTargetCuttingAtPauses()
{
    // Falas de 8 s separadas por pausas de 1 s: juntam até passar o alvo.
    QList<QPair<qint64, qint64>> speech;
    for (qint64 s = 0; s < 90'000; s += 9'000) {
        speech.append({s, s + 8'000});
    }
    const QList<Chunk> chunks = FileChunks::plan(speech, 30'000, 40'000);
    QVERIFY(chunks.size() >= 2);
    for (const Chunk &c : chunks) {
        QVERIFY(c.endMs - c.startMs <= 40'000);
        // Todo corte cai numa pausa: o começo e o fim são bordas de fala.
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
    QCOMPARE(chunks.size(), 2); // um minuto de silêncio não vai junto
    QCOMPARE(chunks[1].startMs, 60'000);
}

void FileChunksTest::mergeOffsetsTimestamps()
{
    TranscriptionResult a;
    a.text = QStringLiteral("um dois");
    a.segments = {{0, 1000, QStringLiteral("um")}, {1000, 2000, QStringLiteral("dois")}};
    TranscriptionResult b;
    b.text = QStringLiteral("três"); // nuvem: sem marcas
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
    QCOMPARE(FileChunks::toMarkdown(QStringLiteral("reuniao.mp3"), segs, QString()),
             QStringLiteral("# reuniao.mp3\n\n**[00:00:00]** Olá.\n\n**[01:02:03]** Fim.\n\n"));
    QCOMPARE(FileChunks::toMarkdown(QStringLiteral("x"), {}, QStringLiteral("só texto")), QStringLiteral("# x\n\nsó texto\n"));
}

void FileChunksTest::sliceKeepsTheRightBytes()
{
    QTemporaryDir dir;
    const QString in = QStringLiteral(SURR_FIXTURES "/audio/fleurs-ptbr-1.wav");
    const QString out = dir.filePath(QStringLiteral("corte.wav"));
    QVERIFY(FileChunks::sliceWav(in, out, 1000, 3000));
    QCOMPARE(FileChunks::wavDurationMs(out), 2000);
    QFile a(in), b(out);
    QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
    a.seek(44 + 1000 * 32);
    b.seek(44);
    QCOMPARE(b.read(64000), a.read(64000));
    QCOMPARE(b.permissions() & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());
}

QTEST_GUILESS_MAIN(FileChunksTest)
#include "FileChunksTest.moc"
