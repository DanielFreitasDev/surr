#include "CepifyProvider.h"
#include "GroqProvider.h"
#include "ProviderErrors.h"
#include "TranscriptionResult.h"

#include <QNetworkAccessManager>
#include <QTest>

using namespace surr;

class ProviderTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void groqDefaults();
    void groqTierChangesUploadLimit();
    void cepifyDefaults();
    void cepifyNormalizesBaseUrl_data();
    void cepifyNormalizesBaseUrl();
    void serverMessageIsExtracted_data();
    void serverMessageIsExtracted();
    void httpStatusMapsToActionableText_data();
    void httpStatusMapsToActionableText();
    void networkErrorsSeparateProxyCauses();
    void billableFailuresAreNeverRetried();

private:
    QNetworkAccessManager nam;
};

void ProviderTest::groqDefaults()
{
    GroqProvider p(&nam);
    QCOMPARE(p.id(), QStringLiteral("groq"));
    QCOMPARE(p.endpoint().toString(),
             QStringLiteral("https://api.groq.com/openai/v1/audio/transcriptions"));
    // Without a key there is nothing to try; the error has to be "not
    // configured", not a request that comes back 401.
    QVERIFY(!p.isConfigured());
    p.setApiKey(QStringLiteral("gsk_example"));
    QVERIFY(p.isConfigured());
}

void ProviderTest::groqTierChangesUploadLimit()
{
    GroqProvider p(&nam);
    QCOMPARE(p.maxUploadBytes(), 25LL * 1024 * 1024);
    p.setDeveloperTier(true);
    QCOMPARE(p.maxUploadBytes(), 100LL * 1024 * 1024);
}

void ProviderTest::cepifyDefaults()
{
    CepifyProvider p(&nam);
    QCOMPARE(p.id(), QStringLiteral("cepify"));
    // No default address: nothing is configured until the user enters the server.
    QVERIFY(!p.endpoint().isValid());
    QVERIFY(!p.healthUrl().isValid());
    p.setApiKey(QStringLiteral("key"));
    QVERIFY(!p.isConfigured());
    p.setBaseUrl(QStringLiteral("https://whisper.example.com"));
    QVERIFY(p.isConfigured());
    QCOMPARE(p.healthUrl().toString(), QStringLiteral("https://whisper.example.com/health"));
    QCOMPARE(p.maxUploadBytes(), 100LL * 1024 * 1024);
}

void ProviderTest::cepifyNormalizesBaseUrl_data()
{
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("expected");

    const QString canonical = QStringLiteral("https://whisper.example.com");
    QTest::newRow("canonical") << canonical << canonical;
    QTest::newRow("no scheme") << QStringLiteral("whisper.example.com") << canonical;
    QTest::newRow("trailing slash") << canonical + QStringLiteral("/") << canonical;
    // The server's USO.md shows the base with /v1; pasting from there must not produce /v1/v1/...
    QTest::newRow("with /v1") << canonical + QStringLiteral("/v1") << canonical;
    QTest::newRow("with /v1/") << canonical + QStringLiteral("/v1/") << canonical;
    QTest::newRow("explicit http") << QStringLiteral("http://192.168.0.5:8000")
                                    << QStringLiteral("http://192.168.0.5:8000");
    QTest::newRow("spaces") << QStringLiteral("  whisper.example.com  ") << canonical;
    // The local machine without a scheme becomes http: a local server has no certificate.
    QTest::newRow("localhost without scheme") << QStringLiteral("localhost:8000")
                                           << QStringLiteral("http://localhost:8000");
    QTest::newRow("loopback with /v1") << QStringLiteral("127.0.0.1:11434/v1")
                                      << QStringLiteral("http://127.0.0.1:11434");
}

void ProviderTest::cepifyNormalizesBaseUrl()
{
    QFETCH(QString, input);
    QFETCH(QString, expected);
    QCOMPARE(CepifyProvider::normalizeBaseUrl(input), expected);

    CepifyProvider p(&nam);
    p.setBaseUrl(input);
    QCOMPARE(p.endpoint().toString(), expected + QStringLiteral("/v1/audio/transcriptions"));
}

void ProviderTest::serverMessageIsExtracted_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("expected");

    QTest::newRow("openai format")
        << QByteArrayLiteral(R"({"error":{"message":"Invalid API Key","type":"invalid_request"}})")
        << QStringLiteral("Invalid API Key");
    QTest::newRow("error string")
        << QByteArrayLiteral(R"({"error":"boom"})") << QStringLiteral("boom");
    QTest::newRow("message at the root")
        << QByteArrayLiteral(R"({"message":"nope"})") << QStringLiteral("nope");
    QTest::newRow("detail (FastAPI)")
        << QByteArrayLiteral(R"({"detail":"missing key"})") << QStringLiteral("missing key");
    // 0.8: the providers with their own format.
    QTest::newRow("deepgram")
        << QByteArrayLiteral(R"({"err_code":"INVALID_AUTH","err_msg":"Invalid credentials.","request_id":"x"})")
        << QStringLiteral("Invalid credentials.");
    QTest::newRow("elevenlabs")
        << QByteArrayLiteral(R"({"detail":{"status":"invalid_api_key","message":"Invalid API key"}})")
        << QStringLiteral("Invalid API key");
    QTest::newRow("FastAPI validation")
        << QByteArrayLiteral(R"({"detail":[{"loc":["body","model_id"],"msg":"field required"}]})")
        << QStringLiteral("field required");
    QTest::newRow("empty validation") << QByteArrayLiteral(R"({"detail":[]})") << QString();
    // Cloudflare blocks with a short plain text, not JSON.
    QTest::newRow("cloudflare plain text")
        << QByteArrayLiteral("Your request was blocked")
        << QStringLiteral("Your request was blocked");
    QTest::newRow("empty") << QByteArray() << QString();
}

void ProviderTest::serverMessageIsExtracted()
{
    QFETCH(QByteArray, body);
    QFETCH(QString, expected);
    QCOMPARE(ProviderErrors::extractServerMessage(body), expected);
}

void ProviderTest::httpStatusMapsToActionableText_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<TranscriptionError>("kind");

    QTest::newRow("401") << 401 << TranscriptionError::Authentication;
    QTest::newRow("403") << 403 << TranscriptionError::Authentication;
    QTest::newRow("413") << 413 << TranscriptionError::PayloadTooLarge;
    QTest::newRow("429") << 429 << TranscriptionError::RateLimited;
    QTest::newRow("400") << 400 << TranscriptionError::BadRequest;
    QTest::newRow("500") << 500 << TranscriptionError::ServerError;
    QTest::newRow("503") << 503 << TranscriptionError::ServerError;
}

void ProviderTest::httpStatusMapsToActionableText()
{
    QFETCH(int, status);
    QFETCH(TranscriptionError, kind);

    const auto f = ProviderErrors::fromHttpStatus(status, {}, QStringLiteral("Groq"));
    QCOMPARE(f.kind, kind);
    QCOMPARE(f.httpStatus, status);
    // An actionable sentence is never just the number.
    QVERIFY(!f.message.isEmpty());
    QVERIFY(f.message.size() > 10);

    if (status == 429) {
        const auto withRetry =
            ProviderErrors::fromHttpStatus(429, {}, QStringLiteral("Groq"), 30);
        QCOMPARE(withRetry.retryAfterSeconds, 30);
        QVERIFY(withRetry.message.contains(QStringLiteral("30")));
    }
}

void ProviderTest::networkErrorsSeparateProxyCauses()
{
    // This machine sits behind a mandatory squid. The two proxy failures call
    // for opposite actions, so they cannot become the same sentence:
    // "proxy unreachable" says to check the address; "the proxy refused the
    // tunnel" means the address is right.
    const auto unreachable = ProviderErrors::fromNetworkError(
        QNetworkReply::ProxyConnectionRefusedError, QStringLiteral("refused"),
        QStringLiteral("Groq"));
    QCOMPARE(unreachable.kind, TranscriptionError::Network);
    QVERIFY(unreachable.message.contains(QStringLiteral("proxy"), Qt::CaseInsensitive));

    const auto refusedTunnel = ProviderErrors::fromNetworkError(
        QNetworkReply::UnknownProxyError,
        QStringLiteral("Tunnel connection failed: 503 Service Unavailable"),
        QStringLiteral("Groq"));
    QCOMPARE(refusedTunnel.kind, TranscriptionError::ProxyRefused);
    QVERIFY(refusedTunnel.message.contains(QStringLiteral("503")));
    QVERIFY(unreachable.message != refusedTunnel.message);

    const auto timeout = ProviderErrors::fromNetworkError(
        QNetworkReply::TimeoutError, {}, QStringLiteral("Groq"));
    QCOMPARE(timeout.kind, TranscriptionError::Timeout);

    const auto cancelled = ProviderErrors::fromNetworkError(
        QNetworkReply::OperationCanceledError, {}, QStringLiteral("Groq"));
    QCOMPARE(cancelled.kind, TranscriptionError::Cancelled);
}

void ProviderTest::billableFailuresAreNeverRetried()
{
    // A 5xx or a timeout may have been processed and billed on the other
    // side. Retrying on its own would risk billing twice for the same dictation.
    for (auto kind : {TranscriptionError::ServerError, TranscriptionError::Timeout,
                      TranscriptionError::RateLimited, TranscriptionError::Authentication,
                      TranscriptionError::PayloadTooLarge}) {
        TranscriptionFailure f;
        f.kind = kind;
        QVERIFY2(!ProviderErrors::isRetryable(f), "a billable failure must not be retried on its own");
    }

    TranscriptionFailure network;
    network.kind = TranscriptionError::Network;
    QVERIFY(ProviderErrors::isRetryable(network));
}

QTEST_MAIN(ProviderTest)
#include "ProviderTest.moc"
