#include "LocalProvider.h"
#include "VadAnalyzer.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/**
 * The Local service and the VAD against the fake engine: preload, fallback to
 * the CPU when the GPU dies, idle unloading, cancellation, deadlines and the
 * VAD's fail-open behavior. No GPU and no real model.
 */
class LocalProviderTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        dir.reset(new QTemporaryDir);
        log = dir->filePath(QStringLiteral("requests.log"));
        qputenv("SURR_FAKE_LOG", log.toLocal8Bit());
        qunsetenv("SURR_FAKE_CRASH_ON");
        qunsetenv("SURR_FAKE_TEXT");
        model = dir->filePath(QStringLiteral("model.gguf"));
        QFile f(model);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("fake gguf");
        f.close();
        wav = dir->filePath(QStringLiteral("a.wav"));
        QFile w(wav);
        QVERIFY(w.open(QIODevice::WriteOnly));
        w.write(QByteArray(44 + 32000, '\0')); // 1 s
        w.close();
        p.reset(new LocalProvider);
        p->setEnginePath(QStringLiteral(FAKE_ENGINE_PATH));
        p->setModel(QStringLiteral("test"), model);
        p->setAccelerator(QStringLiteral("gpu"));
    }

    void notConfiguredWithoutModel();
    void transcribesAndReportsSegments();
    void preloadMeansOneLoadOnly();
    void gpuCrashRetriesOnCpuWithNotice();
    void cpuCrashFailsWithFriendlyMessage();
    void unloadAfterIdleZeroStopsEngine();
    void neverUnloadDuringCycle();
    void cancelReportsCancelled();
    void timeoutsFollowThePlan();
    void vadReportsSpeech();
    void vadFailsOpenWhenEngineIsMissing();

private:
    QStringList ops() const
    {
        QFile f(log);
        if (!f.open(QIODevice::ReadOnly)) {
            return {};
        }
        QStringList out;
        for (const QByteArray &line : f.readAll().split('\n')) {
            if (!line.isEmpty()) {
                out << QString::fromUtf8(line);
            }
        }
        return out;
    }
    int count(const QString &prefix) const
    {
        int n = 0;
        for (const QString &o : ops()) {
            n += o.startsWith(prefix) ? 1 : 0;
        }
        return n;
    }

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<LocalProvider> p;
    QString log, model, wav;
};

void LocalProviderTest::notConfiguredWithoutModel()
{
    p->setModel(QStringLiteral("x"), dir->filePath(QStringLiteral("does-not-exist.gguf")));
    QVERIFY(!p->isConfigured());
    QSignalSpy failed(p.get(), &ITranscriptionProvider::failed);
    p->transcribe(wav, {});
    QCOMPARE(failed.count(), 1);
    const auto f = failed.first().first().value<TranscriptionFailure>();
    QCOMPARE(f.kind, TranscriptionError::NotConfigured);
    QVERIFY(f.message.contains(QLatin1String("Local models")));
}

void LocalProviderTest::transcribesAndReportsSegments()
{
    qputenv("SURR_FAKE_TEXT", "olá mundo");
    QSignalSpy done(p.get(), &ITranscriptionProvider::finished);
    p->transcribe(wav, {});
    QVERIFY(done.wait(5000));
    const auto r = done.first().first().value<TranscriptionResult>();
    QCOMPARE(r.text, QStringLiteral("olá mundo"));
    QCOMPARE(r.provider, QStringLiteral("local"));
    QCOMPARE(r.model, QStringLiteral("test"));
    QCOMPARE(r.segments.size(), 1);
    QVERIFY(r.notice.isEmpty());
    QVERIFY(!p->isBusy());
}

void LocalProviderTest::preloadMeansOneLoadOnly()
{
    QSignalSpy loaded(p.get(), &LocalProvider::loadedChanged);
    p->preload();
    QVERIFY(loaded.wait(5000));
    QVERIFY(p->isLoaded());
    QSignalSpy done(p.get(), &ITranscriptionProvider::finished);
    p->transcribe(wav, {});
    QVERIFY(done.wait(5000));
    QCOMPARE(count(QStringLiteral("load ")), 1);
    QCOMPARE(count(QStringLiteral("transcribe ")), 1);
}

void LocalProviderTest::gpuCrashRetriesOnCpuWithNotice()
{
    qputenv("SURR_FAKE_CRASH_ON", "transcribe@gpu");
    QSignalSpy done(p.get(), &ITranscriptionProvider::finished);
    QSignalSpy failed(p.get(), &ITranscriptionProvider::failed);
    p->transcribe(wav, {});
    QVERIFY(done.wait(8000));
    QCOMPARE(failed.count(), 0);
    const auto r = done.first().first().value<TranscriptionResult>();
    QVERIFY(r.notice.contains(QLatin1String("CPU")));
    // The first engine came up with gpu and died; the second, with cpu, transcribed.
    QVERIFY(ops().contains(QStringLiteral("transcribe --accelerator gpu")));
    QVERIFY(ops().contains(QStringLiteral("transcribe --accelerator cpu")));

    // The next load tries the GPU again.
    qunsetenv("SURR_FAKE_CRASH_ON");
    QSignalSpy loaded(p.get(), &LocalProvider::loadedChanged);
    p->preload();
    QVERIFY(QTest::qWaitFor([&] { return ops().contains(QStringLiteral("load --accelerator gpu"))
                                         && count(QStringLiteral("load --accelerator gpu")) >= 2; }, 5000));
}

void LocalProviderTest::cpuCrashFailsWithFriendlyMessage()
{
    p->setAccelerator(QStringLiteral("cpu"));
    qputenv("SURR_FAKE_CRASH_ON", "transcribe");
    QSignalSpy failed(p.get(), &ITranscriptionProvider::failed);
    p->transcribe(wav, {});
    QVERIFY(failed.wait(5000));
    const auto f = failed.first().first().value<TranscriptionFailure>();
    QCOMPARE(f.message, QStringLiteral("The local engine stopped responding. Try again."));
    QVERIFY(!f.message.contains(QLatin1String("crashed")));
}

void LocalProviderTest::unloadAfterIdleZeroStopsEngine()
{
    p->setUnloadMinutes(0);
    QSignalSpy loaded(p.get(), &LocalProvider::loadedChanged);
    QSignalSpy done(p.get(), &ITranscriptionProvider::finished);
    p->transcribe(wav, {});
    QVERIFY(done.wait(5000));
    QVERIFY(QTest::qWaitFor([&] { return !p->isLoaded(); }, 3000));
    QCOMPARE(loaded.last().first().toBool(), false);
}

void LocalProviderTest::neverUnloadDuringCycle()
{
    p->setUnloadMinutes(0);
    p->setCycleActive(true); // the key is held down
    QSignalSpy loaded(p.get(), &LocalProvider::loadedChanged);
    p->preload();
    QVERIFY(loaded.wait(5000));
    QTest::qWait(400);
    QVERIFY(p->isLoaded());
    p->setCycleActive(false);
    QVERIFY(QTest::qWaitFor([&] { return !p->isLoaded(); }, 3000));
}

void LocalProviderTest::cancelReportsCancelled()
{
    // Without a "slow" mode in the fake's transcribe, cancellation is tested
    // during the load: the request leaves at once, without waiting for the engine.
    QSignalSpy failed(p.get(), &ITranscriptionProvider::failed);
    p->transcribe(wav, {});
    p->cancel();
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().first().value<TranscriptionFailure>().kind, TranscriptionError::Cancelled);
    QVERIFY(!p->isBusy());
    // No late result escapes after the cancellation.
    QSignalSpy done(p.get(), &ITranscriptionProvider::finished);
    QTest::qWait(500);
    QCOMPARE(done.count(), 0);
}

void LocalProviderTest::timeoutsFollowThePlan()
{
    QCOMPARE(LocalProvider::transcribeTimeoutMs(1'000, true), 60'000);
    QCOMPARE(LocalProvider::transcribeTimeoutMs(30'000, true), 300'000);
    QCOMPARE(LocalProvider::transcribeTimeoutMs(1'000, false), 300'000);
    QCOMPARE(LocalProvider::transcribeTimeoutMs(60'000, false), 1'200'000);
}

void LocalProviderTest::vadReportsSpeech()
{
    qputenv("SURR_FAKE_SPEECH_MS", "1200");
    VadAnalyzer vad;
    vad.setEnginePath(QStringLiteral(FAKE_ENGINE_PATH));
    VadResult got;
    bool done = false;
    vad.analyze(wav, {}, dir->filePath(QStringLiteral("trimmed.wav")), [&](const VadResult &r) {
        got = r;
        done = true;
    });
    QVERIFY(QTest::qWaitFor([&] { return done; }, 5000));
    QVERIFY(got.ok);
    QCOMPARE(got.speechMs, 1200);
    QCOMPARE(got.segments.size(), 1);
    QCOMPARE(got.trimmedPath, dir->filePath(QStringLiteral("trimmed.wav")));
    QVERIFY(ops().contains(QStringLiteral("vad --accelerator cpu")));
}

void LocalProviderTest::vadFailsOpenWhenEngineIsMissing()
{
    VadAnalyzer vad;
    vad.setEnginePath(QStringLiteral("/does/not/exist/surr-engine"));
    VadResult got;
    got.ok = true;
    bool done = false;
    vad.analyze(wav, {}, QString(), [&](const VadResult &r) {
        got = r;
        done = true;
    });
    QVERIFY(QTest::qWaitFor([&] { return done; }, 5000));
    QVERIFY(!got.ok);
    QCOMPARE(got.error, QStringLiteral("not_started"));
}

QTEST_GUILESS_MAIN(LocalProviderTest)
#include "LocalProviderTest.moc"
