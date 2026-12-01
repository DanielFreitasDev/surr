#include "AudioFileDecoder.h"
#include "EngineClient.h"
#include "FileChunks.h"
#include "FileTranscriptionJob.h"
#include "ITranscriptionProvider.h"
#include "VadAnalyzer.h"

#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

namespace {
/// Provedor falso: devolve "pedaço N" e guarda a duração de cada pedaço.
class RecordingProvider : public ITranscriptionProvider
{
public:
    QList<qint64> chunkMs;
    QString id() const override { return QStringLiteral("falso"); }
    QString displayName() const override { return id(); }
    bool isConfigured() const override { return true; }
    qint64 maxUploadBytes() const override { return 1 << 30; }
    bool isBusy() const override { return false; }
    void transcribe(const QString &wav, const Options &) override
    {
        chunkMs << FileChunks::wavDurationMs(wav);
        TranscriptionResult r;
        r.text = QStringLiteral("pedaço %1").arg(chunkMs.size());
        r.provider = id();
        QMetaObject::invokeMethod(this, [this, r] { Q_EMIT finished(r); }, Qt::QueuedConnection);
    }
    void cancel() override {}
};
} // namespace

/**
 * Rótulo `media`: arquivos de verdade em cada formato, gerados pelo ffmpeg a
 * partir de um clipe do FLEURS, decodificados para WAV 16 kHz mono; o plano B
 * (ffmpeg em processo à parte); e a transcrição de um arquivo longo em pedaços,
 * com o VAD de verdade e um provedor falso.
 */
class MediaDecodeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpeg.isEmpty()) {
            QSKIP("ffmpeg ausente: não há como gerar os arquivos de teste");
        }
        QVERIFY(dir.isValid());
    }

    void decodesEveryFormat_data();
    void decodesEveryFormat();
    void ffmpegPlanBWorks();
    void longFileIsTranscribedInChunks();

private:
    QString make(const QString &ext, const QStringList &extra = {})
    {
        const QString out = dir.filePath(QStringLiteral("fala.") + ext);
        if (QFile::exists(out)) {
            return out;
        }
        QProcess p;
        QStringList args{QStringLiteral("-nostdin"), QStringLiteral("-loglevel"), QStringLiteral("error"), QStringLiteral("-y")};
        if (ext == QLatin1String("mp4") || ext == QLatin1String("mkv") || ext == QLatin1String("webm")) {
            // Vídeo de verdade: uma imagem preta mais a trilha de áudio.
            args << QStringLiteral("-f") << QStringLiteral("lavfi") << QStringLiteral("-i")
                 << QStringLiteral("color=c=black:s=64x64:d=8");
        }
        args << QStringLiteral("-i") << QStringLiteral(SURR_FIXTURES "/audio/fleurs-ptbr-1.wav") << extra
             << QStringLiteral("-shortest") << out;
        p.start(ffmpeg, args);
        p.waitForFinished(60'000);
        return out;
    }
    QPair<bool, qint64> decode(const QString &file, bool forceFfmpeg, QString *via = nullptr)
    {
        AudioFileDecoder dec;
        dec.setForceFfmpeg(forceFfmpeg);
        bool ok = false, done = false;
        qint64 ms = 0;
        const QString out = dir.filePath(QStringLiteral("saida.wav"));
        dec.decode(file, out, [&](bool o, const QString &, qint64 m, const QString &v) {
            ok = o;
            ms = m;
            done = true;
            if (via) {
                *via = v;
            }
        });
        [[maybe_unused]] const bool finished = QTest::qWaitFor([&] { return done; }, 60'000);
        QFile w(out);
        if (ok && w.open(QIODevice::ReadOnly)) {
            const QByteArray h = w.read(44);
            // 16 kHz, mono, 16 bits.
            const quint32 rate = quint8(h[24]) | (quint8(h[25]) << 8) | (quint8(h[26]) << 16);
            ok = ok && rate == 16000 && h[22] == 1 && h[34] == 16;
        }
        return {ok, ms};
    }

    QTemporaryDir dir;
    QString ffmpeg;
};

void MediaDecodeTest::decodesEveryFormat_data()
{
    QTest::addColumn<QString>("ext");
    QTest::addColumn<QStringList>("extra");
    QTest::newRow("wav") << QStringLiteral("wav") << QStringList{};
    QTest::newRow("mp3") << QStringLiteral("mp3") << QStringList{};
    QTest::newRow("m4a") << QStringLiteral("m4a") << QStringList{QStringLiteral("-c:a"), QStringLiteral("aac")};
    QTest::newRow("ogg") << QStringLiteral("ogg") << QStringList{QStringLiteral("-c:a"), QStringLiteral("libvorbis")};
    QTest::newRow("opus") << QStringLiteral("opus") << QStringList{QStringLiteral("-c:a"), QStringLiteral("libopus")};
    QTest::newRow("flac") << QStringLiteral("flac") << QStringList{};
    QTest::newRow("mp4") << QStringLiteral("mp4") << QStringList{QStringLiteral("-c:a"), QStringLiteral("aac")};
    QTest::newRow("mkv") << QStringLiteral("mkv") << QStringList{QStringLiteral("-c:a"), QStringLiteral("libopus")};
    QTest::newRow("webm") << QStringLiteral("webm") << QStringList{QStringLiteral("-c:a"), QStringLiteral("libopus")};
}

void MediaDecodeTest::decodesEveryFormat()
{
    QFETCH(QString, ext);
    QFETCH(QStringList, extra);
    const QString file = make(ext, extra);
    QVERIFY2(QFile::exists(file), qPrintable(file));
    QString via;
    const auto [ok, ms] = decode(file, false, &via);
    QVERIFY2(ok, qPrintable(ext));
    // O clipe tem 7,1 s; codecs com atraso inicial podem somar alguns ms.
    QVERIFY2(qAbs(ms - 7100) < 400, qPrintable(QStringLiteral("%1: %2 ms").arg(ext).arg(ms)));
    qInfo().noquote() << ext << "→" << ms << "ms, via" << via;
}

void MediaDecodeTest::ffmpegPlanBWorks()
{
    QString via;
    const auto [ok, ms] = decode(make(QStringLiteral("mp3")), true, &via);
    QVERIFY(ok);
    QCOMPARE(via, QStringLiteral("ffmpeg"));
    QVERIFY(qAbs(ms - 7100) < 400);
    // Arquivo que não é áudio: falha controlada, sem travar.
    QFile junk(dir.filePath(QStringLiteral("lixo.mp3")));
    QVERIFY(junk.open(QIODevice::WriteOnly));
    junk.write("isto não é áudio");
    junk.close();
    QVERIFY(!decode(junk.fileName(), false).first);
}

void MediaDecodeTest::longFileIsTranscribedInChunks()
{
    // ~79,7 s: os três clipes (7,14 + 6,78 + 6,66 s) repetidos três vezes,
    // cada um seguido de 2 s de silêncio.
    const QString list = dir.filePath(QStringLiteral("lista.txt"));
    QFile l(list);
    QVERIFY(l.open(QIODevice::WriteOnly));
    for (int r = 0; r < 3; ++r) {
        for (const char *c : {"fleurs-ptbr-1", "silencio-2s", "fleurs-ptbr-2", "silencio-2s", "fleurs-ptbr-3", "silencio-2s"}) {
            l.write("file '" SURR_FIXTURES "/audio/" + QByteArray(c) + ".wav'\n");
        }
    }
    l.close();
    const QString longFile = dir.filePath(QStringLiteral("longo.mp3"));
    QProcess p;
    p.start(ffmpeg, {QStringLiteral("-nostdin"), QStringLiteral("-loglevel"), QStringLiteral("error"), QStringLiteral("-y"),
                     QStringLiteral("-f"), QStringLiteral("concat"), QStringLiteral("-safe"), QStringLiteral("0"),
                     QStringLiteral("-i"), list, longFile});
    QVERIFY(p.waitForFinished(60'000));

    RecordingProvider provider;
    VadAnalyzer vad;
    vad.setEnginePath(QStringLiteral(SURR_ENGINE_BIN));
    FileTranscriptionJob job(&provider, &vad);
    QStringList stages;
    connect(&job, &FileTranscriptionJob::progress, this, [&](const QString &s, double) {
        if (stages.isEmpty() || stages.last() != s) {
            stages << s;
        }
    });
    FileTranscription result;
    bool done = false;
    job.start(longFile, [&](const FileTranscription &r) { result = r; done = true; });
    QVERIFY(QTest::qWaitFor([&] { return done; }, 120'000));
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY(qAbs(result.durationMs - 79'740) < 1'000);
    QVERIFY2(provider.chunkMs.size() >= 2, "um arquivo de 80 s vira mais de um pedaço");
    for (qint64 ms : std::as_const(provider.chunkMs)) {
        QVERIFY2(ms <= 40'000, qPrintable(QString::number(ms)));
    }
    QCOMPARE(result.segments.size(), provider.chunkMs.size());
    // Marcas somadas: cada trecho começa depois do anterior.
    for (int i = 1; i < result.segments.size(); ++i) {
        QVERIFY(result.segments[i].startMs >= result.segments[i - 1].endMs - 1);
    }
    QVERIFY(stages.contains(QStringLiteral("Convertendo o áudio…")));
    QVERIFY(stages.contains(QStringLiteral("Pronto")));
    qInfo().noquote() << "pedaços (ms):" << provider.chunkMs;

    // Cancelar no meio: termina na hora, sem resultado.
    FileTranscriptionJob job2(&provider, &vad);
    FileTranscription r2;
    bool done2 = false;
    job2.start(longFile, [&](const FileTranscription &r) { r2 = r; done2 = true; });
    QTest::qWait(50);
    job2.cancel();
    QVERIFY(done2);
    QVERIFY(!r2.ok);
}

QTEST_GUILESS_MAIN(MediaDecodeTest)
#include "MediaDecodeTest.moc"
