#include "EngineClient.h"

#include <QFile>
#include <QJsonArray>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>


using namespace surr;

/**
 * The protocol of the real surr-engine (Appendix C of the plan), without a
 * large model: only the built-in VAD and the errors. Proves that the process
 * starts, answers line by line, separates speech from silence and returns
 * stable codes.
 */
class EngineProtocolTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        client = new EngineClient(this);
        client->setProgram(QStringLiteral(SURR_ENGINE_BIN));
        client->setArguments({QStringLiteral("--accelerator"), QStringLiteral("cpu")});
    }
    void cleanup()
    {
        delete client;
        client = nullptr;
    }

    void helloReportsVersionAndCpu();
    void vadFindsSpeechInSpeechClip();
    void vadFindsNothingInSilenceAndNoise();
    void vadTrimsOnlyTheEdges();
    void loadMissingModelIsModelNotFound();
    void transcribeWithoutModelIsNotLoaded();
    void unknownOperationIsBadRequest();
    void invalidWavIsAudioInvalid();
    void chainedRequestsAreNeverBusy();

private:
    EngineReply call(const QJsonObject &req, int timeoutMs = 15000)
    {
        EngineReply out;
        bool done = false;
        client->request(req, timeoutMs, [&](const EngineReply &r) {
            out = r;
            done = true;
        });
        [[maybe_unused]] const bool ok = QTest::qWaitFor([&] { return done; }, timeoutMs + 3000);
        return out;
    }
    static QString fixture(const char *name)
    {
        return QStringLiteral(SURR_FIXTURES "/audio/") + QString::fromLatin1(name);
    }
    QJsonObject vadOf(const char *name, const QString &trimTo = QString())
    {
        QJsonObject req{{QStringLiteral("op"), QStringLiteral("vad")},
                        {QStringLiteral("wav"), fixture(name)},
                        {QStringLiteral("threshold"), 0.30},
                        {QStringLiteral("minSpeechMs"), 250},
                        {QStringLiteral("paddingMs"), 300}};
        if (!trimTo.isEmpty()) {
            req.insert(QStringLiteral("trimTo"), trimTo);
        }
        const EngineReply r = call(req);
        return r.ok ? r.data : QJsonObject{{QStringLiteral("error"), r.code}};
    }

    EngineClient *client = nullptr;
};

void EngineProtocolTest::helloReportsVersionAndCpu()
{
    const EngineReply r = call({{QStringLiteral("op"), QStringLiteral("hello")},
                                {QStringLiteral("protocol"), 1}});
    QVERIFY2(r.ok, qPrintable(r.code));
    QCOMPARE(r.data.value(QStringLiteral("protocol")).toInt(), 1);
    QVERIFY(r.data.value(QStringLiteral("engine")).toString().startsWith(QLatin1String("transcribe.cpp")));
    // With --accelerator cpu only the CPU is registered: Vulkan is not even touched.
    QCOMPARE(r.data.value(QStringLiteral("backends")).toArray(), QJsonArray{QStringLiteral("cpu")});
    QCOMPARE(r.data.value(QStringLiteral("gpuAllowed")).toBool(), false);
}

void EngineProtocolTest::vadFindsSpeechInSpeechClip()
{
    for (const char *clip : {"fleurs-ptbr-1.wav", "fleurs-ptbr-2.wav", "fleurs-ptbr-3.wav"}) {
        const QJsonObject r = vadOf(clip);
        QVERIFY2(r.value(QStringLiteral("segments")).toArray().size() >= 1, clip);
        QVERIFY2(r.value(QStringLiteral("speechMs")).toInt() > 2000, clip);
    }
}

void EngineProtocolTest::vadFindsNothingInSilenceAndNoise()
{
    for (const char *clip : {"silence-2s.wav", "noise-2s.wav"}) {
        const QJsonObject r = vadOf(clip);
        QVERIFY2(!r.contains(QStringLiteral("error")), clip);
        QCOMPARE(r.value(QStringLiteral("segments")).toArray().size(), 0);
        QCOMPARE(r.value(QStringLiteral("speechMs")).toInt(), 0);
    }
}

void EngineProtocolTest::vadTrimsOnlyTheEdges()
{
    QTemporaryDir dir;
    const QString out = dir.filePath(QStringLiteral("trimmed.wav"));
    const QJsonObject r = vadOf("fleurs-ptbr-1.wav", out);
    const QJsonObject trimmed = r.value(QStringLiteral("trimmed")).toObject();
    QCOMPARE(trimmed.value(QStringLiteral("path")).toString(), out);
    QVERIFY(QFile::exists(out));
    // Everything between the first and the last speech stays: the cut covers
    // all segments, with 300 ms of padding on each side (up to the file edge).
    const QJsonArray segs = r.value(QStringLiteral("segments")).toArray();
    const qint64 first = segs.first().toArray().at(0).toInteger();
    const qint64 last = segs.last().toArray().at(1).toInteger();
    QVERIFY(trimmed.value(QStringLiteral("startMs")).toInteger() <= first);
    QVERIFY(trimmed.value(QStringLiteral("endMs")).toInteger() >= last);
    QCOMPARE(trimmed.value(QStringLiteral("startMs")).toInteger(), qMax<qint64>(0, first - 300));
    QCOMPARE(QFile(out).permissions() & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
}

void EngineProtocolTest::loadMissingModelIsModelNotFound()
{
    const EngineReply r = call({{QStringLiteral("op"), QStringLiteral("load")},
                                {QStringLiteral("model"), QStringLiteral("/does/not/exist.gguf")}});
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("model_not_found"));
}

void EngineProtocolTest::transcribeWithoutModelIsNotLoaded()
{
    const EngineReply r = call({{QStringLiteral("op"), QStringLiteral("transcribe")},
                                {QStringLiteral("wav"), fixture("fleurs-ptbr-1.wav")}});
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("not_loaded"));
}

void EngineProtocolTest::unknownOperationIsBadRequest()
{
    const EngineReply r = call({{QStringLiteral("op"), QStringLiteral("format_disk")}});
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("bad_request"));
}

void EngineProtocolTest::invalidWavIsAudioInvalid()
{
    QTemporaryDir dir;
    QFile f(dir.filePath(QStringLiteral("not-a-wav.wav")));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("this is not a wav");
    f.close();
    const EngineReply r = call({{QStringLiteral("op"), QStringLiteral("vad")},
                                {QStringLiteral("wav"), f.fileName()}});
    QVERIFY(!r.ok);
    QCOMPARE(r.code, QStringLiteral("audio_invalid"));
}


// Regression (0.2 review): the engine wrote the reply before marking itself
// free, and a request sent as soon as the reply arrived (as the LocalProvider
// does with load → transcribe) sometimes came back "busy" — measured by the
// reviewer: 930 of 20,000. Talks to the process directly, without the
// EngineClient, to send the next request at the same instant.
void EngineProtocolTest::chainedRequestsAreNeverBusy()
{
    QProcess engine;
    engine.start(QStringLiteral(SURR_ENGINE_BIN), {QStringLiteral("--accelerator"), QStringLiteral("cpu")});
    QVERIFY(engine.waitForStarted(10000));
    constexpr int kTotal = 5000;
    int busy = 0;
    for (int i = 0; i < kTotal; ++i) {
        engine.write(QByteArrayLiteral("{\"op\":\"hello\",\"protocol\":1,\"id\":") + QByteArray::number(i)
                     + QByteArrayLiteral("}\n"));
        while (!engine.canReadLine()) {
            QVERIFY2(engine.waitForReadyRead(10000), "the engine did not answer");
        }
        const QByteArray line = engine.readLine();
        busy += line.contains("\"busy\"") ? 1 : 0;
    }
    engine.closeWriteChannel();
    QVERIFY(engine.waitForFinished(10000));
    QCOMPARE(busy, 0);
}

QTEST_GUILESS_MAIN(EngineProtocolTest)
#include "EngineProtocolTest.moc"
