#include "LlmModelInstaller.h"
#include "MockHttp.h"
#include "ModelCatalog.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/**
 * The "Download and install in Ollama" button (0.6): Ollama and the file
 * server are MockHttp, on 127.0.0.1. What is proven: the order of the steps,
 * the recipe that reaches /api/create, that nothing is downloaded without
 * Ollama, that a file with the wrong checksum never reaches Ollama and that
 * the cache is left clean.
 */
class LlmModelInstallerTest : public QObject
{
    Q_OBJECT

private:
    QNetworkAccessManager nam;
    QTemporaryDir cache;
    const QByteArray file = QByteArray(300 * 1024, 'g') + QByteArrayLiteral("end of the model");

    static QString sha(const QByteArray &b)
    {
        return QString::fromLatin1(QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex());
    }
    PostProcessModelEntry entry() const
    {
        PostProcessModelEntry e;
        e.id = QStringLiteral("surr-ditado-e2b");
        e.ollamaName = QStringLiteral("surr-ditado:e2b");
        e.file = QStringLiteral("model.gguf");
        e.bytes = file.size();
        e.sha256 = sha(file);
        e.renderer = QStringLiteral("gemma4");
        e.parser = QStringLiteral("gemma4");
        e.parameters = QJsonObject{{QStringLiteral("temperature"), 0}, {QStringLiteral("num_ctx"), 8192}};
        return e;
    }
    QByteArray blobPath() const { return "/api/blobs/sha256:" + sha(file).toLatin1(); }
    /// Installer with a temporary cache that accepts the file from 127.0.0.1.
    LlmModelInstaller *installer()
    {
        auto *i = new LlmModelInstaller(&nam, this);
        i->setCacheDirectory(cache.path());
        i->setAllowLoopbackHttpForTesting(true);
        return i;
    }
    /// Waits for a final state (`done`, `failed` or `idle`) and returns it.
    static QString waitEnd(QSignalSpy &spy, int timeoutMs = 15'000)
    {
        QElapsedTimer t;
        t.start();
        int seen = 0;
        while (t.elapsed() < timeoutMs) {
            while (seen < spy.count()) {
                const QString s = spy.at(seen++).at(1).toString();
                if (s == QLatin1String("done") || s == QLatin1String("failed") || s == QLatin1String("idle")) {
                    return s;
                }
            }
            spy.wait(100);
        }
        return QString();
    }
    static QList<QByteArray> calls(const MockHttp &m)
    {
        QList<QByteArray> out;
        for (const auto &r : m.requests) {
            out << r.method + ' ' + r.path;
        }
        return out;
    }
    void ollamaRoutes(MockHttp &m, int blobHead)
    {
        m.routes["/api/version"] = {{200, "{\"version\":\"0.40.19\"}"}};
        m.routes[blobPath()] = {{blobHead, "{}"}, {201, ""}};
        m.routes["/api/create"] = {{200, "{\"status\":\"success\"}"}};
        m.routes["/files/model.gguf"] = {{200, file}};
    }
    QUrl fileUrl(const MockHttp &m) const { return QUrl(m.base(QStringLiteral("/files/model.gguf"))); }

private Q_SLOTS:
    void rootComesFromTheProfileAddress();
    void installsWhenOllamaLacksTheFile();
    void skipsDownloadWhenOllamaHasTheFile();
    void stopsBeforeDownloadingWhenOllamaIsDown();
    void showsOllamaErrorOnCreate();
    void wrongHashNeverReachesOllama();
    void cancelDuringDownloadReturnsToIdle();
    void oneRequestAtATime();
    void catalogValidatesPostProcessModels();
    void builtinCatalogIsValid();
};

void LlmModelInstallerTest::rootComesFromTheProfileAddress()
{
    QCOMPARE(LlmModelInstaller::ollamaRoot(QStringLiteral("http://localhost:11434/v1")).toString(),
             QStringLiteral("http://localhost:11434"));
    QCOMPARE(LlmModelInstaller::ollamaRoot(QStringLiteral(" http://server:11434/v1/ ")).toString(),
             QStringLiteral("http://server:11434"));
    QCOMPARE(LlmModelInstaller::ollamaRoot(QStringLiteral("http://server:11434/")).toString(),
             QStringLiteral("http://server:11434"));
    QCOMPARE(LlmModelInstaller::ollamaRoot(QString()).toString(), QStringLiteral("http://localhost:11434"));
}

void LlmModelInstallerTest::installsWhenOllamaLacksTheFile()
{
    MockHttp m;
    ollamaRoutes(m, 404);
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QSignalSpy progress(i, &LlmModelInstaller::progress);
    QVERIFY(i->start(entry(), m.base(QStringLiteral("/v1")), fileUrl(m)));
    QCOMPARE(waitEnd(states), QStringLiteral("done"));

    QStringList seq;
    for (const auto &s : states) {
        seq << s.at(1).toString();
    }
    QCOMPARE(seq, (QStringList{QStringLiteral("checking"), QStringLiteral("downloading"),
                               QStringLiteral("sending"), QStringLiteral("creating"), QStringLiteral("done")}));
    QCOMPARE(calls(m), (QList<QByteArray>{"GET /api/version", "HEAD " + blobPath(), "GET /files/model.gguf",
                                          "POST " + blobPath(), "POST /api/create"}));
    QVERIFY(progress.count() > 0);
    // The file reaches Ollama whole.
    QCOMPARE(m.requests.at(3).body, file);
    // The recipe is the catalog's, with the file referenced by its checksum.
    const QJsonObject create = QJsonDocument::fromJson(m.requests.at(4).body).object();
    QCOMPARE(create.value(QStringLiteral("model")).toString(), QStringLiteral("surr-ditado:e2b"));
    QCOMPARE(create.value(QStringLiteral("files")).toObject().value(QStringLiteral("model.gguf")).toString(),
             QStringLiteral("sha256:") + sha(file));
    QCOMPARE(create.value(QStringLiteral("renderer")).toString(), QStringLiteral("gemma4"));
    QCOMPARE(create.value(QStringLiteral("parser")).toString(), QStringLiteral("gemma4"));
    QCOMPARE(create.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("num_ctx")).toInt(), 8192);
    QCOMPARE(create.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("temperature")).toInt(), 0);
    QCOMPARE(create.value(QStringLiteral("stream")).toBool(true), false);
    // The cache stays empty: Ollama keeps its own copy.
    QVERIFY(QDir(cache.path()).entryList(QDir::Files).isEmpty());
    QCOMPARE(i->state(QStringLiteral("surr-ditado-e2b")), QStringLiteral("done"));
    QVERIFY(!i->isActive());
}

void LlmModelInstallerTest::skipsDownloadWhenOllamaHasTheFile()
{
    MockHttp m;
    ollamaRoutes(m, 200);
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QVERIFY(i->start(entry(), m.base(QStringLiteral("/v1")), fileUrl(m)));
    QCOMPARE(waitEnd(states), QStringLiteral("done"));
    QCOMPARE(calls(m), (QList<QByteArray>{"GET /api/version", "HEAD " + blobPath(), "POST /api/create"}));
}

void LlmModelInstallerTest::stopsBeforeDownloadingWhenOllamaIsDown()
{
    MockHttp files;
    files.routes["/files/model.gguf"] = {{200, file}};
    // A port that was just released: nobody is listening on it.
    QTcpServer closed;
    QVERIFY(closed.listen(QHostAddress::LocalHost));
    const quint16 port = closed.serverPort();
    closed.close();
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QSignalSpy failed(i, &LlmModelInstaller::failed);
    QVERIFY(i->start(entry(), QStringLiteral("http://127.0.0.1:%1/v1").arg(port), fileUrl(files)));
    QCOMPARE(waitEnd(states), QStringLiteral("failed"));
    QCOMPARE(failed.constFirst().at(1).toString(), QStringLiteral("ollama_unreachable"));
    QVERIFY(i->message(QStringLiteral("surr-ditado-e2b")).contains(QStringLiteral("did not answer")));
    QVERIFY(files.requests.isEmpty());
}

void LlmModelInstallerTest::showsOllamaErrorOnCreate()
{
    MockHttp m;
    ollamaRoutes(m, 200);
    m.routes["/api/create"] = {{400, R"({"error":"unknown renderer \"gemma4\""})"}};
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QVERIFY(i->start(entry(), m.base(QStringLiteral("/v1")), fileUrl(m)));
    QCOMPARE(waitEnd(states), QStringLiteral("failed"));
    const QString msg = i->message(QStringLiteral("surr-ditado-e2b"));
    QVERIFY2(msg.contains(QStringLiteral("unknown renderer")), qPrintable(msg));
    QVERIFY2(msg.contains(QStringLiteral("0.40.19")), qPrintable(msg));
}

void LlmModelInstallerTest::wrongHashNeverReachesOllama()
{
    MockHttp m;
    ollamaRoutes(m, 404);
    PostProcessModelEntry e = entry();
    e.sha256 = sha("another file");
    m.routes["/api/blobs/sha256:" + e.sha256.toLatin1()] = {{404, "{}"}};
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QSignalSpy failed(i, &LlmModelInstaller::failed);
    QVERIFY(i->start(e, m.base(QStringLiteral("/v1")), fileUrl(m)));
    QCOMPARE(waitEnd(states), QStringLiteral("failed"));
    QCOMPARE(failed.constFirst().at(1).toString(), QStringLiteral("hash_mismatch"));
    for (const auto &r : m.requests) {
        QVERIFY2(r.method != "POST", r.path.constData());
    }
    QVERIFY(QDir(cache.path()).entryList(QDir::Files).isEmpty());
}

void LlmModelInstallerTest::cancelDuringDownloadReturnsToIdle()
{
    MockHttp m;
    ollamaRoutes(m, 404);
    m.routes["/files/model.gguf"] = {{200, file, 5'000}};
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QVERIFY(i->start(entry(), m.base(QStringLiteral("/v1")), fileUrl(m)));
    QTRY_VERIFY(i->state(QStringLiteral("surr-ditado-e2b")) == QLatin1String("downloading"));
    i->cancel(QStringLiteral("surr-ditado-e2b"));
    QCOMPARE(waitEnd(states), QStringLiteral("idle"));
    QVERIFY(!i->isActive());
    for (const auto &r : m.requests) {
        QVERIFY2(r.method != "POST", r.path.constData());
    }
}

void LlmModelInstallerTest::oneRequestAtATime()
{
    MockHttp m;
    ollamaRoutes(m, 404);
    m.routes["/files/model.gguf"] = {{200, file, 2'000}};
    LlmModelInstaller *i = installer();
    QSignalSpy states(i, &LlmModelInstaller::stateChanged);
    QVERIFY(i->start(entry(), m.base(QStringLiteral("/v1")), fileUrl(m)));
    QVERIFY(!i->start(entry(), m.base(QStringLiteral("/v1")), fileUrl(m)));
    QCOMPARE(waitEnd(states), QStringLiteral("done"));
}

void LlmModelInstallerTest::catalogValidatesPostProcessModels()
{
    const QByteArray voice = R"({"id":"voice","repository":"org/voice","revision":"0123456789abcdef0123456789abcdef01234567",
        "file":"voice.gguf","bytes":10,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "license":"MIT","default":true})";
    auto withPost = [&](const QByteArray &post) {
        return ModelCatalog::fromJson("{\"models\":[" + voice + "],\"postProcessModels\":[" + post + "]}");
    };
    const QByteArray good = R"({"id":"text","ollamaName":"surr-ditado:e2b","repository":"org/text",
        "revision":"0123456789abcdef0123456789abcdef01234567","file":"text.gguf","bytes":10,
        "sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef","license":"Apache 2.0",
        "ollama":{"renderer":"gemma4","parser":"gemma4","parameters":{"temperature":0,"num_ctx":8192}}})";
    const ModelCatalog ok = withPost(good);
    QVERIFY2(ok.validate().isEmpty(), qPrintable(ok.validate().join(QLatin1Char('\n'))));
    const PostProcessModelEntry *e = ok.findPostProcessModel(QStringLiteral("text"));
    QVERIFY(e);
    QCOMPARE(e->renderer, QStringLiteral("gemma4"));
    QCOMPARE(e->parameters.value(QStringLiteral("num_ctx")).toInt(), 8192);
    QCOMPARE(e->url().toString(),
             QStringLiteral("https://huggingface.co/org/text/resolve/0123456789abcdef0123456789abcdef01234567/text.gguf"));

    QByteArray badName = good;
    badName.replace("surr-ditado:e2b", "Surr Ditado");
    QVERIFY(withPost(badName).validate().join(QLatin1Char(' ')).contains(QStringLiteral("Ollama name")));
    QByteArray badRevision = good;
    badRevision.replace("0123456789abcdef0123456789abcdef01234567", "main");
    QVERIFY(withPost(badRevision).validate().join(QLatin1Char(' ')).contains(QStringLiteral("revision")));
    QByteArray badRecipe = good;
    badRecipe.replace("\"renderer\":\"gemma4\"", "\"renderer\":\"gemma4\\nFROM /etc\"");
    QVERIFY(withPost(badRecipe).validate().join(QLatin1Char(' ')).contains(QStringLiteral("renderer")));
}

void LlmModelInstallerTest::builtinCatalogIsValid()
{
    const ModelCatalog c = ModelCatalog::builtin();
    QVERIFY2(c.validate().isEmpty(), qPrintable(c.validate().join(QLatin1Char('\n'))));
    QVERIFY(!c.postProcessModels().isEmpty());
}

QTEST_GUILESS_MAIN(LlmModelInstallerTest)
#include "LlmModelInstallerTest.moc"
