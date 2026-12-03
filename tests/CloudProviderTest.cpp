// Cliente da nuvem (0.8): o catálogo e o pedido de cada provedor, conferidos
// contra um servidor HTTP falso no próprio computador. Nenhuma chave de
// verdade e nenhuma rede: o que se prova é o formato que sai daqui, campo a
// campo, como a documentação de cada provedor pede (conferida em 2026-12-03).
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

/// Servidor HTTP mínimo: guarda cada pedido inteiro e responde o que mandarem.
class CaptureServer : public QObject
{
    Q_OBJECT
public:
    struct Request {
        QByteArray method;
        QByteArray path;
        QByteArray query;
        QHash<QByteArray, QByteArray> headers; ///< nomes em minúsculas
        QByteArray body;
    };
    QList<Request> requests;
    int status = 200;
    QByteArray response = R"({"text":"olá mundo"})";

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
            return; // o corpo ainda está chegando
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

/// As partes de um corpo multipart, na ordem: "nome=valor" (o arquivo vira
/// "file=<arquivo>").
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
            break; // fim
        }
        const int next = r.body.indexOf(boundary, start);
        if (next < 0) {
            break;
        }
        const QByteArray part = r.body.mid(start + 2, next - start - 4); // sem o \r\n de cada lado
        const int split = part.indexOf("\r\n\r\n");
        const QByteArray head = part.left(split);
        const QByteArray value = part.mid(split + 4);
        const QRegularExpressionMatch name = QRegularExpression(QStringLiteral("name=\"([^\"]+)\""))
                                                 .match(QString::fromUtf8(head));
        if (head.contains("filename=")) {
            out << QStringLiteral("file=<arquivo>");
        } else {
            out << name.captured(1) + QLatin1Char('=') + QString::fromUtf8(value);
        }
        pos = next;
    }
    return out;
}

/// Lista de "nome=valor" escrita em texto UTF-8 (o projeto proíbe o cast
/// implícito de const char* para QString).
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
    m_wav = m_dir.filePath(QStringLiteral("fala.wav"));
    const QByteArray silence(3200, '\0'); // 0,1 s
    m_wavBytes = WavWriter::buildHeader({16000, 1, 16}, silence.size()) + silence;
    QFile f(m_wav);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(m_wavBytes);
}

void CloudProviderTest::catalogIsValid()
{
    const QList<TranscriptionProfile> &all = TranscriptionProfiles::all();
    QVERIFY2(all.size() >= 11, "catálogo embutido vazio ou ilegível");
    for (const QString &id : {QStringLiteral("groq"), QStringLiteral("cepify"), QStringLiteral("custom"),
                              QStringLiteral("openai"), QStringLiteral("deepgram"), QStringLiteral("elevenlabs")}) {
        QVERIFY2(TranscriptionProfiles::find(id), qPrintable(id));
    }
    for (const TranscriptionProfile &p : all) {
        if (!p.custom) {
            // A chave vai junto: endereço fixo é sempre https.
            QCOMPARE(QUrl(p.baseUrl).scheme(), QStringLiteral("https"));
            QVERIFY2(!p.defaultModel.isEmpty(), qPrintable(p.id));
        }
        // A chave emprestada tem de apontar para um perfil que existe no
        // Pós-processamento.
        if (!p.sharesKeyWith.isEmpty()) {
            QVERIFY2(LlmProfiles::find(p.sharesKeyWith), qPrintable(p.id));
        }
    }
    // Quem já usava o surr continua com os mesmos padrões.
    QCOMPARE(TranscriptionProfiles::get(QStringLiteral("groq")).defaultModel, QStringLiteral("whisper-large-v3-turbo"));
    QCOMPARE(TranscriptionProfiles::get(QStringLiteral("cepify")).maxUploadBytes, 100LL * 1024 * 1024);
}

void CloudProviderTest::catalogRejectsBrokenEntries_data()
{
    QTest::addColumn<QByteArray>("json");
    const QByteArray good = R"({"id":"x","name":"X","dialect":"multipart","baseUrl":"https://x.example/v1",)"
                            R"("path":"/audio/transcriptions","auth":"bearer","defaultModel":"m"})";
    QTest::newRow("sem https") << QByteArray(good).replace("https://", "http://");
    QTest::newRow("dialeto") << QByteArray(good).replace("multipart", "grpc");
    QTest::newRow("autenticação") << QByteArray(good).replace("bearer", "basic");
    QTest::newRow("caminho") << QByteArray(good).replace("/audio/transcriptions", "audio");
    QTest::newRow("sem modelo") << QByteArray(good).replace(R"("defaultModel":"m")", R"("defaultModel":"")");
    QTest::newRow("vocabulário") << QByteArray(good).replace(R"("auth")", R"("vocabulary":"lista","auth")");
    QTest::newRow("padrão fora da lista")
        << QByteArray(good).replace(R"("defaultModel":"m")", R"("defaultModel":"m","models":[{"id":"n"}])");
    QTest::newRow("personalizado com chave de outro")
        << QByteArray(R"({"id":"c","name":"C","dialect":"multipart","custom":true,"path":"/a","auth":"bearer",)"
                      R"("sharesKeyWith":"openai"})");
    QTest::newRow("id repetido") << QByteArray(good).append(',').append(good).prepend('[').append(']');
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
    // O gpt-transcribe troca o idioma e recebe termos; vale também para uma
    // versão datada do mesmo modelo.
    for (const QString &model : {QStringLiteral("gpt-transcribe"), QStringLiteral("gpt-transcribe-2026-11-01")}) {
        const TranscriptionProfile p = openai.forModel(model);
        QCOMPARE(p.languageField, QStringLiteral("languages[]"));
        QCOMPARE(p.vocabulary, TranscriptionProfile::Vocabulary::TermList);
        QCOMPARE(p.vocabularyField, QStringLiteral("keywords[]"));
    }
    const TranscriptionProfile whisper = openai.forModel(QStringLiteral("whisper-1"));
    QCOMPARE(whisper.languageField, QStringLiteral("language"));
    QCOMPARE(whisper.vocabulary, TranscriptionProfile::Vocabulary::Prompt);
    // Um nome parecido não pega a sobreposição de outro modelo.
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

    const QByteArray bearer = "Bearer chave-de-teste";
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
                                << QByteArray("chave-de-teste")
                                << L({"model_id=scribe_v3", "language_code=pt", "keyterms=GETRAN",
                                               "keyterms=DETRAN", "tag_audio_events=false"});
    QTest::newRow("servidor próprio") << QStringLiteral("cepify") << QStringLiteral("") << QByteArray("/v1/audio/transcriptions")
                                      << QByteArray("authorization") << bearer
                                      << L({"model=whisper-large-v3-turbo", "language=pt", "temperature=0.0",
                                                     "response_format=json", "hotwords=GETRAN, DETRAN"});
    QTest::newRow("personalizado") << QStringLiteral("custom") << QStringLiteral("meu-modelo") << QByteArray("/v1/audio/transcriptions")
                                   << QByteArray("authorization") << bearer
                                   << L({"model=meu-modelo", "language=pt", "temperature=0.0",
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
    p.setApiKey(QStringLiteral("chave-de-teste"));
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
    QCOMPARE(done.first().first().value<TranscriptionResult>().text, QStringLiteral("olá mundo"));

    QCOMPARE(server.requests.size(), 1);
    const CaptureServer::Request &r = server.requests.first();
    QCOMPARE(r.method, QByteArray("POST"));
    QCOMPARE(r.path, path);
    QCOMPARE(r.headers.value(authHeader), authValue);
    // O cabeçalho da chave é um só: nenhum Bearer sobrando onde a chave é outra.
    if (authHeader != "authorization") {
        QVERIFY(!r.headers.contains("authorization"));
    }
    QVERIFY(r.headers.value("user-agent").startsWith("surr/"));
    const QStringList got = multipartFields(r);
    QVERIFY2(!got.isEmpty(), r.body.left(200).constData());
    // O arquivo vai por último (a xAI exige); antes dele, exatamente os
    // campos esperados, na ordem.
    QCOMPARE(got.last(), QStringLiteral("file=<arquivo>"));
    QCOMPARE(got.mid(0, got.size() - 1), fields);
}

void CloudProviderTest::openRouterIdentifiesTheApp()
{
    CaptureServer server;
    CloudProvider p(pointedAt(QStringLiteral("openrouter"), server), &m_nam);
    p.setApiKey(QStringLiteral("chave-de-teste"));
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    p.transcribe(m_wav, {});
    QVERIFY(done.wait(5000));
    QCOMPARE(server.requests.first().headers.value("x-title"), QByteArray("surr"));
    QVERIFY(server.requests.first().headers.contains("http-referer"));
}

void CloudProviderTest::reconfiguringDoesNotRelabelTheRequestInFlight()
{
    // O daemon reconfigura o mesmo objeto a cada recarga; um pedido que já
    // saiu fica com o provedor e o modelo de quando saiu.
    CaptureServer server;
    CloudProvider p(pointedAt(QStringLiteral("groq"), server), &m_nam);
    p.setApiKey(QStringLiteral("chave-de-teste"));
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
    server.response = R"({"results":{"channels":[{"alternatives":[{"transcript":"olá deepgram"}]}]}})";
    CloudProvider p(pointedAt(QStringLiteral("deepgram"), server), &m_nam);
    p.setApiKey(QStringLiteral("chave-de-teste"));
    p.setVocabulary(QString(), {QStringLiteral("GETRAN"), QStringLiteral("C++")});
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    ITranscriptionProvider::Options options;
    options.language = QStringLiteral("pt");
    p.transcribe(m_wav, options);
    QVERIFY(done.wait(5000));
    QCOMPARE(done.first().first().value<TranscriptionResult>().text, QStringLiteral("olá deepgram"));

    const CaptureServer::Request &r = server.requests.first();
    QCOMPARE(r.path, QByteArray("/v1/listen"));
    QCOMPARE(r.headers.value("authorization"), QByteArray("Token chave-de-teste"));
    QCOMPARE(r.headers.value("content-type"), QByteArray("audio/wav"));
    QCOMPARE(r.body, m_wavBytes); // o áudio cru, sem formulário
    // "+" vai codificado: cru, a Deepgram o leria como espaço.
    QCOMPARE(r.query, QByteArray("model=nova-3&smart_format=true&language=pt&keyterm=GETRAN&keyterm=C%2B%2B"));
}

void CloudProviderTest::deepgramDetectsLanguageWhenAutomatic()
{
    CaptureServer server;
    server.response = R"({"results":{"channels":[{"alternatives":[{"transcript":"oi"}]}]}})";
    CloudProvider p(pointedAt(QStringLiteral("deepgram"), server), &m_nam);
    p.setApiKey(QStringLiteral("chave-de-teste"));
    QSignalSpy done(&p, &ITranscriptionProvider::finished);
    p.transcribe(m_wav, {}); // idioma automático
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
    // Sem chave, um servidor da rede em http serve (a chave é opcional).
    QVERIFY(lan.isConfigured());
    // Com chave, não: ela iria aberta pela rede.
    lan.setApiKey(QStringLiteral("chave-de-teste"));
    QVERIFY(!lan.isConfigured());
    QVERIFY(lan.configurationProblem().contains(QStringLiteral("https")));
    QSignalSpy failed(&lan, &ITranscriptionProvider::failed);
    lan.transcribe(m_wav, {});
    QVERIFY(failed.wait(2000));
    QCOMPARE(failed.first().first().value<TranscriptionFailure>().kind, TranscriptionError::NotConfigured);

    // No próprio computador, http com chave é aceito.
    CloudProvider local(TranscriptionProfiles::get(QStringLiteral("custom")), &m_nam);
    local.setBaseUrl(QStringLiteral("http://localhost:8000"));
    local.setModel(QStringLiteral("whisper"));
    local.setApiKey(QStringLiteral("chave-de-teste"));
    QVERIFY(local.isConfigured());
    QVERIFY(CloudProvider::keyMayTravel(QUrl(QStringLiteral("https://api.groq.com/openai/v1"))));
    QVERIFY(!CloudProvider::keyMayTravel(QUrl(QStringLiteral("ftp://exemplo.com/v1"))));
}

void CloudProviderTest::termsAreSanitized()
{
    const QStringList in{QStringLiteral("GETRAN"), QStringLiteral("getran"), QStringLiteral("<tag>"),
                         QStringLiteral("linha\nquebrada"), QStringLiteral("palavra-muito-comprida-demais-para-cinquenta-caracteres-ok"),
                         QStringLiteral("um dois tres quatro cinco seis"), QStringLiteral("  C++  "), QStringLiteral("[x]")};
    QCOMPARE(CloudProvider::sanitizeTerms(in, 100, 50, 5),
             (QStringList{QStringLiteral("GETRAN"), QStringLiteral("tag"), QStringLiteral("linha quebrada"),
                          QStringLiteral("C++"), QStringLiteral("x")}));
    QCOMPARE(CloudProvider::sanitizeTerms(in, 2).size(), 2);
}

void CloudProviderTest::modelListIsFilteredAndSorted()
{
    CaptureServer server;
    server.response = R"({"data":[{"id":"whisper-large-v3-turbo"},{"id":"llama-3.3-70b"},{"id":"whisper-large-v3"}]})";
    QStringList got;
    QString error = QStringLiteral("não respondeu");
    bool called = false;
    CloudProvider::listModels(pointedAt(QStringLiteral("groq"), server), QString(), QStringLiteral("chave-de-teste"),
                              &m_nam, this, [&](const QStringList &models, const QString &e) {
                                  got = models;
                                  error = e;
                                  called = true;
                              });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QVERIFY(error.isEmpty());
    QCOMPARE(got, (QStringList{QStringLiteral("whisper-large-v3"), QStringLiteral("whisper-large-v3-turbo")}));
    QCOMPARE(server.requests.first().path, QByteArray("/v1/models"));
    QCOMPARE(server.requests.first().headers.value("authorization"), QByteArray("Bearer chave-de-teste"));
}

void CloudProviderTest::modelListReportsRefusedKey()
{
    CaptureServer server;
    server.status = 401;
    server.response = R"({"error":{"message":"Invalid API Key"}})";
    QString error;
    bool called = false;
    CloudProvider::listModels(pointedAt(QStringLiteral("openai"), server), QString(), QStringLiteral("errada"), &m_nam,
                              this, [&](const QStringList &, const QString &e) {
                                  error = e;
                                  called = true;
                              });
    QTRY_VERIFY_WITH_TIMEOUT(called, 5000);
    QCOMPARE(error, QStringLiteral("a chave foi recusada"));
    // Quem não publica lista diz isso, sem pedido nenhum.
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
