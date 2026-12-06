// Cloud client (0.8): the catalog and each provider's request, checked
// against a fake HTTP server on the local machine. No real key and no
// network: what is proven is the format that leaves here, field by field, as
// each provider's documentation asks (checked on 2026-12-03).
#include "CloudProvider.h"
#include "LlmClient.h"
#include "TranscriptionProfiles.h"
#include "WavWriter.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace surr;

namespace {

/// Minimal HTTP server: keeps each whole request and answers what it is told to.
class CaptureServer : public QObject
{
    Q_OBJECT
public:
    struct Request {
        QByteArray method;
        QByteArray path;
        QByteArray query;
        QHash<QByteArray, QByteArray> headers; ///< names in lowercase
        QByteArray body;
    };
    QList<Request> requests;
    int status = 200;
    QByteArray response = R"({"text":"hello world"})";

    CaptureServer()
    {
        server.listen(QHostAddress::LocalHost);
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, this, [this, s] { handle(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }
    QString base(const QString &suffix = QString()) const
    {
        return QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(suffix);
    }

private:
    void handle(QTcpSocket *s)
    {
        QByteArray &buffer = buffers[s];
        buffer += s->readAll();
        const int headerEnd = buffer.indexOf("\r\n\r\n");
        if (headerEnd < 0) {
            return;
        }
        Request r;
        const QList<QByteArray> lines = buffer.left(headerEnd).split('\n');
        const QList<QByteArray> first = lines.first().trimmed().split(' ');
        r.method = first.value(0);
        const QByteArray target = first.value(1);
        const int q = target.indexOf('?');
        r.path = q < 0 ? target : target.left(q);
        r.query = q < 0 ? QByteArray() : target.mid(q + 1);
        for (int i = 1; i < lines.size(); ++i) {
            const int colon = lines[i].indexOf(':');
            if (colon > 0) {
                r.headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
            }
        }
        const int length = r.headers.value("content-length").toInt();
        if (buffer.size() < headerEnd + 4 + length) {
            return; // the body is still arriving
        }
        r.body = buffer.mid(headerEnd + 4, length);
        buffers.remove(s);
        requests.append(r);
        const QByteArray reply = "HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: application/json\r\n"
                                 "Content-Length: " + QByteArray::number(response.size())
                                 + "\r\nConnection: close\r\n\r\n" + response;
        s->write(reply);
        s->disconnectFromHost();
    }

    QTcpServer server;
    QHash<QTcpSocket *, QByteArray> buffers;
};

/// The parts of a multipart body, in order: "name=value" (the file becomes
/// "file=<file>").
QStringList multipartFields(const CaptureServer::Request &r)
{
    const QByteArray type = r.headers.value("content-type");
    const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("boundary=\"?([^\";]+)\"?"))
                                          .match(QString::fromLatin1(type));
    if (!m.hasMatch()) {
        return {};
    }
    const QByteArray boundary = "--" + m.captured(1).toLatin1();
    QStringList out;
    int pos = r.body.indexOf(boundary);
    while (pos >= 0) {
        const int start = pos + boundary.size();
        if (r.body.mid(start, 2) == "--") {
            break; // end
        }
        const int next = r.body.indexOf(boundary, start);
        if (next < 0) {
            break;
        }
        const QByteArray part = r.body.mid(start + 2, next - start - 4); // without the \r\n on each side
        const int split = part.indexOf("\r\n\r\n");
        const QByteArray head = part.left(split);
        const QByteArray value = part.mid(split + 4);
        const QRegularExpressionMatch name = QRegularExpression(QStringLiteral("name=\"([^\"]+)\""))
                                                 .match(QString::fromUtf8(head));
        if (head.contains("filename=")) {
            out << QStringLiteral("file=<file>");
        } else {
            out << name.captured(1) + QLatin1Char('=') + QString::fromUtf8(value);
        }
        pos = next;
    }
    return out;
}

/// List of "name=value" written as UTF-8 text (the project forbids the implicit
/// const char* to QString cast).
QStringList L(std::initializer_list<const char *> items)
{
    QStringList out;
    for (const char *i : items) {
        out << QString::fromUtf8(i);
    }
    return out;
}

} // namespace

class CloudProviderTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    QString m_wav;
    QByteArray m_wavBytes;
    QNetworkAccessManager m_nam;

    TranscriptionProfile pointedAt(const QString &id, const CaptureServer &server)
    {
        TranscriptionProfile p = TranscriptionProfiles::get(id);
        if (!p.custom) {
            p.baseUrl = server.base(QStringLiteral("/v1"));
        }
        return p;
    }

private Q_SLOTS:
    void initTestCase();
    void catalogIsValid();
    void catalogRejectsBrokenEntries_data();
    void catalogRejectsBrokenEntries();
    void modelOverridesFollowVersions();
    void requestShapePerProvider_data();
    void requestShapePerProvider();
    void openRouterIdentifiesTheApp();
    void reconfiguringDoesNotRelabelTheRequestInFlight();
    void deepgramSendsRawAudio();
    void deepgramDetectsLanguageWhenAutomatic();
    void keyNeverTravelsInClear();
    void termsAreSanitized();
    void modelListIsFilteredAndSorted();
    void modelListReportsRefusedKey();
};

void CloudProviderTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_wav = m_dir.filePath(QStringLiteral("speech.wav"));
    const QByteArray silence(3200, '\0'); // 0.1 s
    m_wavBytes = WavWriter::buildHeader({16000, 1, 16}, silence.size()) + silence;
    QFile f(m_wav);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(m_wavBytes);
}

void CloudProviderTest::catalogIsValid()
{
    const QList<TranscriptionProfile> &all = TranscriptionProfiles::all();
    QVERIFY2(all.size() >= 11, "built-in catalog empty or unreadable");
    for (const QString &id : {QStringLiteral("groq"), QStringLiteral("cepify"), QStringLiteral("custom"),
                              QStringLiteral("openai"), QStringLiteral("deepgram"), QStringLiteral("elevenlabs")}) {
        QVERIFY2(TranscriptionProfiles::find(id), qPrintable(id));
    }
    for (const TranscriptionProfile &p : all) {
        if (!p.custom) {
            // The key travels with it: a fixed address is always https.
            QCOMPARE(QUrl(p.baseUrl).scheme(), QStringLiteral("https"));
            QVERIFY2(!p.defaultModel.isEmpty(), qPrintable(p.id));
        }
        // The borrowed key must point to a profile that exists in
        // Post-processing.
        if (!p.sharesKeyWith.isEmpty()) {
            QVERIFY2(LlmProfiles::find(p.sharesKeyWith), qPrintable(p.id));
        }
    }
    // Whoever already used surr keeps the same defaults.
    QCOMPARE(TranscriptionProfiles::get(QStringLiteral("groq")).defaultModel, QStringLiteral("whisper-large-v3-turbo"));
    QCOMPARE(TranscriptionProfiles::get(QStringLiteral("cepify")).maxUploadBytes, 100LL * 1024 * 1024);
}

void CloudProviderTest::catalogRejectsBrokenEntries_data()
{
    QTest::addColumn<QByteArray>("json");
    const QByteArray good = R"({"id":"x","name":"X","dialect":"multipart","baseUrl":"https://x.example/v1",)"
                            R"("path":"/audio/transcriptions","auth":"bearer","defaultModel":"m"})";
    QTest::newRow("no https") << QByteArray(good).replace("https://", "http://");
    QTest::newRow("dialect") << QByteArray(good).replace("multipart", "grpc");
    QTest::newRow("authentication") << QByteArray(good).replace("bearer", "basic");
    QTest::newRow("path") << QByteArray(good).replace("/audio/transcriptions", "audio");
    QTest::newRow("no model") << QByteArray(good).replace(R"("defaultModel":"m")", R"("defaultModel":"")");
    QTest::newRow("vocabulary") << QByteArray(good).replace(R"("auth")", R"("vocabulary":"bogus","auth")");
    QTest::newRow("default outside the list")
        << QByteArray(good).replace(R"("defaultModel":"m")", R"("defaultModel":"m","models":[{"id":"n"}])");
    QTest::newRow("custom with another provider's key")
        << QByteArray(R"({"id":"c","name":"C","dialect":"multipart","custom":true,"path":"/a","auth":"bearer",)"
                      R"("sharesKeyWith":"openai"})");
    QTest::newRow("duplicate id") << QByteArray(good).append(',').append(good).prepend('[').append(']');
}

void CloudProviderTest::catalogRejectsBrokenEntries()
{
    QFETCH(QByteArray, json);
    const QByteArray doc = json.startsWith('[') ? QByteArray("{\"providers\":" + json + "}")
                                                : QByteArray("{\"providers\":[" + json + "]}");
    QString error;
    QVERIFY(TranscriptionProfiles::fromJson(doc, &error).isEmpty());
    QVERIFY(!error.isEmpty());
}

void CloudProviderTest::modelOverridesFollowVersions()
{
    const TranscriptionProfile openai = TranscriptionProfiles::get(QStringLiteral("openai"));
    // gpt-transcribe changes the language field and receives terms; this also
    // holds for a dated version of the same model.
    for (const QString &model : {QStringLiteral("gpt-transcribe"), QStringLiteral("gpt-transcribe-2026-11-01")}) {
        const TranscriptionProfile p = openai.forModel(model);
        QCOMPARE(p.languageField, QStringLiteral("languages[]"));
        QCOMPARE(p.vocabulary, TranscriptionProfile::Vocabulary::TermList);
        QCOMPARE(p.vocabularyField, QStringLiteral("keywords[]"));
    }
    const TranscriptionProfile whisper = openai.forModel(QStringLiteral("whisper-1"));
    QCOMPARE(whisper.languageField, QStringLiteral("language"));
    QCOMPARE(whisper.vocabulary, TranscriptionProfile::Vocabulary::Prompt);
    // A similar name does not pick up another model's override.
    QCOMPARE(openai.forModel(QStringLiteral("gpt-4o-transcribe")).languageField, QStringLiteral("language"));
}

void CloudProviderTest::requestShapePerProvider_data()
{
    QTest::addColumn<QString>("provider");
    QTest::addColumn<QString>("model");
    QTest::addColumn<QByteArray>("path");
    QTest::addColumn<QByteArray>("authHeader");
    QTest::addColumn<QByteArray>("authValue");
    QTest::addColumn<QStringList>("fields");

    const QByteArray bearer = "Bearer test-key";
    QTest::newRow("groq") << QStringLiteral("groq") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions") << QByteArray("authorization") << bearer
                          << L({"model=whisper-large-v3-turbo", "language=pt", "temperature=0.0",
                                         "response_format=json", "prompt=GETRAN, DETRAN."});
    QTest::newRow("openai gpt-transcribe")
        << QStringLiteral("openai") << QStringLiteral("gpt-transcribe") << QByteArray("/v1/audio/transcriptions") << QByteArray("authorization") << bearer
        << L({"model=gpt-transcribe", "languages[]=pt", "temperature=0.0", "response_format=json",
                       "keywords[]=GETRAN", "keywords[]=DETRAN"});
    QTest::newRow("openai whisper-1")
        << QStringLiteral("openai") << QStringLiteral("whisper-1") << QByteArray("/v1/audio/transcriptions") << QByteArray("authorization") << bearer
        << L({"model=whisper-1", "language=pt", "temperature=0.0", "response_format=json",
                       "prompt=GETRAN, DETRAN."});
    QTest::newRow("openrouter") << QStringLiteral("openrouter") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions")
                                << QByteArray("authorization") << bearer
                                << L({"model=openai/whisper-large-v3-turbo", "language=pt", "temperature=0.0",
                                               "response_format=json", "prompt=GETRAN, DETRAN."});
    QTest::newRow("mistral") << QStringLiteral("mistral") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions") << QByteArray("authorization")
                             << bearer
                             << L({"model=voxtral-mini-latest", "language=pt", "temperature=0.0",
                                            "context_bias=GETRAN", "context_bias=DETRAN"});
    QTest::newRow("xai") << QStringLiteral("xai") << QStringLiteral("") << QByteArray("/v1/stt") << QByteArray("authorization") << bearer
                         << L({"model=grok-voice-transcribe-2.0", "language=pt", "format=true",
                                        "keyterm=GETRAN", "keyterm=DETRAN"});
    QTest::newRow("together") << QStringLiteral("together") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions")
                              << QByteArray("authorization") << bearer
                              << L({"model=openai/whisper-large-v3", "language=pt", "response_format=json",
                                             "prompt=GETRAN, DETRAN."});
    QTest::newRow("deepinfra") << QStringLiteral("deepinfra") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions")
                               << QByteArray("authorization") << bearer
                               << L({"model=openai/whisper-large-v3-turbo", "language=pt",
                                              "response_format=json", "prompt=GETRAN, DETRAN."});
    QTest::newRow("elevenlabs") << QStringLiteral("elevenlabs") << QStringLiteral("") << QByteArray("/v1/speech-to-text") << QByteArray("xi-api-key")
                                << QByteArray("test-key")
                                << L({"model_id=scribe_v3", "language_code=pt", "keyterms=GETRAN",
                                               "keyterms=DETRAN", "tag_audio_events=false"});
    QTest::newRow("own server") << QStringLiteral("cepify") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions")
                                      << QByteArray("authorization") << bearer
                                      << L({"model=whisper-large-v3-turbo", "language=pt", "temperature=0.0",
                                                     "response_format=json", "hotwords=GETRAN, DETRAN"});
    QTest::newRow("custom") << QStringLiteral("custom") << QStringLiteral("my-model") << QByteArray("/v1/audio/transcriptions")
                                   << QByteArray("authorization") << bearer
                                   << L({"model=my-model", "language=pt", "temperature=0.0",
                                                  "response_format=json", "prompt=GETRAN, DETRAN."});
}

void CloudProviderTest::requestShapePerProvider()
{
    QFETCH(QString, provider);
    QFETCH(QString, model);
    QFETCH(QByteArray, path);
    QFETCH(QByteArray, authHeader);
    QFETCH(QByteArray, authValue);
    QFETCH(QStringList, fields);

    CaptureServer server;
    CloudProvider p(pointedAt(provider, server), &m_nam);
    if (p.profile().custom) {
        p.setBaseUrl(server.base());
    }
    p.setApiKey(QStringLiteral("test-key"));
    p.setModel(model);
    p.setVocabulary(QStringLiteral("GETRAN, DETRAN"), {QStringLiteral("GETRAN"), QStringLiteral("DETRAN")});
    QVERIFY2(p.isConfigured(), qPrintable(p.configurationProblem()));

    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    QSignalSpy failed(&p, &ITranscriptionProvider::failed);
    ITranscriptionProvider::Options options;
    options.language = QStringLiteral("pt");
    p.transcribe(m_wav, options);
    QVERIFY(done.wait(5000));
    QCOMPARE(failed.count(), 0);
    QCOMPARE(done.first().first().value<TranscriptionResult>().text, QStringLiteral("hello world"));

    QCOMPARE(server.requests.size(), 1);
    const CaptureServer::Request &r = server.requests.first();
    QCOMPARE(r.method, QByteArray("POST"));
    QCOMPARE(r.path, path);
    QCOMPARE(r.headers.value(authHeader), authValue);
    // There is a single key header: no stray Bearer where the key goes elsewhere.
    if (authHeader != "authorization") {
        QVERIFY(!r.headers.contains("authorization"));
    }
    QVERIFY(r.headers.value("user-agent").startsWith("surr/"));
    const QStringList got = multipartFields(r);
    QVERIFY2(!got.isEmpty(), r.body.left(200).constData());
    // The file goes last (xAI requires it); before it, exactly the expected
    // fields, in order.
    QCOMPARE(got.last(), QStringLiteral("file=<file>"));
    QCOMPARE(got.mid(0, got.size() - 1), fields);
}

void CloudProviderTest::openRouterIdentifiesTheApp()
{
    CaptureServer server;
    CloudProvider p(pointedAt(QStringLiteral("openrouter"), server), &m_nam);
    p.setApiKey(QStringLiteral("test-key"));
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    p.transcribe(m_wav, {});
    QVERIFY(done.wait(5000));
    QCOMPARE(server.requests.first().headers.value("x-title"), QByteArray("surr"));
    QVERIFY(server.requests.first().headers.contains("http-referer"));
}

void CloudProviderTest::reconfiguringDoesNotRelabelTheRequestInFlight()
{
    // The daemon reconfigures the same object on every reload; a request that
    // already left keeps the provider and model it left with.
    CaptureServer server;
    CloudProvider p(pointedAt(QStringLiteral("groq"), server), &m_nam);
    p.setApiKey(QStringLiteral("test-key"));
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    p.transcribe(m_wav, {});
    p.setProfile(pointedAt(QStringLiteral("openai"), server));
    QVERIFY(done.wait(5000));
    const TranscriptionResult r = done.first().first().value<TranscriptionResult>();
    QCOMPARE(r.provider, QStringLiteral("groq"));
    QCOMPARE(r.model, QStringLiteral("whisper-large-v3-turbo"));
}

void CloudProviderTest::deepgramSendsRawAudio()
{
    CaptureServer server;
    server.response = R"({"results":{"channels":[{"alternatives":[{"transcript":"hello deepgram"}]}]}})";
    CloudProvider p(pointedAt(QStringLiteral("deepgram"), server), &m_nam);
    p.setApiKey(QStringLiteral("test-key"));
    p.setVocabulary(QString(), {QStringLiteral("GETRAN"), QStringLiteral("C++")});
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    ITranscriptionProvider::Options options;
    options.language = QStringLiteral("pt");
    p.transcribe(m_wav, options);
    QVERIFY(done.wait(5000));
    QCOMPARE(done.first().first().value<TranscriptionResult>().text, QStringLiteral("hello deepgram"));

    const CaptureServer::Request &r = server.requests.first();
    QCOMPARE(r.path, QByteArray("/v1/listen"));
    QCOMPARE(r.headers.value("authorization"), QByteArray("Token test-key"));
    QCOMPARE(r.headers.value("content-type"), QByteArray("audio/wav"));
    QCOMPARE(r.body, m_wavBytes); // the raw audio, no form
    // "+" goes encoded: raw, Deepgram would read it as a space.
    QCOMPARE(r.query, QByteArray("model=nova-3&smart_format=true&language=pt&keyterm=GETRAN&keyterm=C%2B%2B"));
}

void CloudProviderTest::deepgramDetectsLanguageWhenAutomatic()
{
    CaptureServer server;
    server.response = R"({"results":{"channels":[{"alternatives":[{"transcript":"oi"}]}]}})";
    CloudProvider p(pointedAt(QStringLiteral("deepgram"), server), &m_nam);
    p.setApiKey(QStringLiteral("test-key"));
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    p.transcribe(m_wav, {}); // automatic language
    QVERIFY(done.wait(5000));
    const QUrlQuery q(QString::fromLatin1(server.requests.first().query));
    QCOMPARE(q.queryItemValue(QStringLiteral("detect_language")), QStringLiteral("true"));
    QVERIFY(!q.hasQueryItem(QStringLiteral("language")));
}

void CloudProviderTest::keyNeverTravelsInClear()
{
    CloudProvider lan(TranscriptionProfiles::get(QStringLiteral("custom")), &m_nam);
    lan.setBaseUrl(QStringLiteral("http://192.168.0.5:8000"));
    lan.setModel(QStringLiteral("whisper"));
    // Without a key, a network server over http is fine (the key is optional).
    QVERIFY(lan.isConfigured());
    // With a key, no: it would travel in the clear over the network.
    lan.setApiKey(QStringLiteral("test-key"));
    QVERIFY(!lan.isConfigured());
    QVERIFY(lan.configurationProblem().contains(QStringLiteral("https")));
    QSignalSpy failed(&lan, &ITranscriptionProvider::failed);
    lan.transcribe(m_wav, {});
    QVERIFY(failed.wait(2000));
    QCOMPARE(failed.first().first().value<TranscriptionFailure>().kind, TranscriptionError::NotConfigured);

    // On the local machine, http with a key is accepted.
    CloudProvider local(TranscriptionProfiles::get(QStringLiteral("custom")), &m_nam);
    local.setBaseUrl(QStringLiteral("http://localhost:8000"));
    local.setModel(QStringLiteral("whisper"));
    local.setApiKey(QStringLiteral("test-key"));
    QVERIFY(local.isConfigured());
    QVERIFY(CloudProvider::keyMayTravel(QUrl(QStringLiteral("https://api.groq.com/openai/v1"))));
    QVERIFY(!CloudProvider::keyMayTravel(QUrl(QStringLiteral("ftp://example.com/v1"))));
}

void CloudProviderTest::termsAreSanitized()
{
    const QStringList in{QStringLiteral("GETRAN"), QStringLiteral("getran"), QStringLiteral("<tag>"),
                         QStringLiteral("broken\nline"), QStringLiteral("word-that-is-far-too-long-for-fifty-characters-really-ok"),
                         QStringLiteral("one two three four five six"), QStringLiteral("  C++  "), QStringLiteral("[x]")};
    QCOMPARE(CloudProvider::sanitizeTerms(in, 100, 50, 5),
             (QStringList{QStringLiteral("GETRAN"), QStringLiteral("tag"), QStringLiteral("broken line"),
                          QStringLiteral("C++"), QStringLiteral("x")}));
    QCOMPARE(CloudProvider::sanitizeTerms(in, 2).size(), 2);
}

void CloudProviderTest::modelListIsFilteredAndSorted()
{
    CaptureServer server;
    server.response = R"({"data":[{"id":"whisper-large-v3-turbo"},{"id":"llama-3.3-70b"},{"id":"whisper-large-v3"}]})";
    QStringList got;
    QString error = QStringLiteral("did not answer");
    bool called = false;
    CloudProvider::listModels(pointedAt(QStringLiteral("groq"), server), QString(), QStringLiteral("test-key"),
                              &m_nam, this, [&](const QStringList &models, const QString &e) {
                                  got = models;
                                  error = e;
                                  called = true;
                              });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(error.isEmpty());
    QCOMPARE(got, (QStringList{QStringLiteral("whisper-large-v3"), QStringLiteral("whisper-large-v3-turbo")}));
    QCOMPARE(server.requests.first().path, QByteArray("/v1/models"));
    QCOMPARE(server.requests.first().headers.value("authorization"), QByteArray("Bearer test-key"));
}

void CloudProviderTest::modelListReportsRefusedKey()
{
    CaptureServer server;
    server.status = 401;
    server.response = R"({"error":{"message":"Invalid API Key"}})";
    QString error;
    bool called = false;
    CloudProvider::listModels(pointedAt(QStringLiteral("openai"), server), QString(), QStringLiteral("wrong"), &m_nam,
                              this, [&](const QStringList &, const QString &e) {
                                  error = e;
                                  called = true;
                              });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QCOMPARE(error, QStringLiteral("the key was refused"));
    // A provider that does not publish a list says so, with no request at all.
    called = false;
    CloudProvider::listModels(TranscriptionProfiles::get(QStringLiteral("elevenlabs")), QString(), QString(), &m_nam,
                              this, [&](const QStringList &, const QString &e) {
                                  error = e;
                                  called = true;
                              });
    QVERIFY(called);
    QVERIFY(!error.isEmpty());
}

QTEST_MAIN(CloudProviderTest)
#include "CloudProviderTest.moc"
