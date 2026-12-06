#include "ProxyResolver.h"

#include <QTest>

using namespace surr;

/**
 * This machine sits behind a mandatory squid, and the KDE autostart does not
 * load `.zshrc`. If this class gets it wrong, the application works when
 * launched from the terminal and fails silently when launched by the session
 * — which is how it really runs.
 */
class ProxyResolverTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void normalizesKdeSpaceFormat_data();
    void normalizesKdeSpaceFormat();
    void parsesRealKioslaverc();
    void parsesEnvironmentModeAndDirect();
    void environmentWinsOverKdeConfig();
    void fallsBackToKdeConfigWhenEnvEmpty();
    void honoursExclusions_data();
    void honoursExclusions();
    void directWhenNothingConfigured();

private:
    /// Literal copy of this machine's kioslaverc.
    static QString realConfig()
    {
        return QStringLiteral(
            "[Proxy Settings]\n"
            "NoProxyFor=.detran.ce.gov.br,localhost,127.0.0.1,127.0.0.1/32,172.16.0.0/12\n"
            "Proxy Config Script=\n"
            "ProxyType=1\n"
            "ReversedException=false\n"
            "ftpProxy=ftp://127.0.0.1 3128\n"
            "httpProxy=http://127.0.0.1 3128\n"
            "httpsProxy=http://127.0.0.1 3128\n"
            "socksProxy=\n");
    }
};

void ProxyResolverTest::normalizesKdeSpaceFormat_data()
{
    QTest::addColumn<QString>("raw");
    QTest::addColumn<QString>("expected");

    // KDE writes the separator as a space. No URL parser accepts that, and
    // the address silently turns into garbage if it is not normalized.
    QTest::newRow("KDE format") << QStringLiteral("http://127.0.0.1 3128")
                                    << QStringLiteral("http://127.0.0.1:3128");
    QTest::newRow("already with a colon") << QStringLiteral("http://127.0.0.1:3128")
                                        << QStringLiteral("http://127.0.0.1:3128");
    QTest::newRow("host name") << QStringLiteral("http://proxy.example 8080")
                                  << QStringLiteral("http://proxy.example:8080");
    QTest::newRow("extra spaces") << QStringLiteral("  http://p 3128  ")
                                    << QStringLiteral("http://p:3128");
    QTest::newRow("empty") << QString() << QString();
}

void ProxyResolverTest::normalizesKdeSpaceFormat()
{
    QFETCH(QString, raw);
    QFETCH(QString, expected);
    QCOMPARE(ProxyResolver::normalizeProxyAddress(raw), expected);
}

void ProxyResolverTest::parsesRealKioslaverc()
{
    const auto config = ProxyResolver::parseKioslaverc(realConfig());
    QVERIFY(config.manual);
    QVERIFY(!config.useEnvironment);
    QCOMPARE(config.httpProxy, QStringLiteral("http://127.0.0.1:3128"));
    QCOMPARE(config.httpsProxy, QStringLiteral("http://127.0.0.1:3128"));
    QCOMPARE(config.noProxyFor.size(), 5);
    QVERIFY(config.noProxyFor.contains(QStringLiteral("localhost")));
}

void ProxyResolverTest::parsesEnvironmentModeAndDirect()
{
    const auto env = ProxyResolver::parseKioslaverc(
        QStringLiteral("[Proxy Settings]\nProxyType=4\n"));
    QVERIFY(env.useEnvironment);
    QVERIFY(!env.manual);

    const auto none = ProxyResolver::parseKioslaverc(
        QStringLiteral("[Proxy Settings]\nProxyType=0\n"));
    QVERIFY(!none.manual);
    QVERIFY(!none.useEnvironment);

    // Keys outside the section must not leak into it.
    const auto other = ProxyResolver::parseKioslaverc(
        QStringLiteral("[Other]\nhttpProxy=http://errado 1\n[Proxy Settings]\nProxyType=1\n"));
    QVERIFY(other.httpProxy.isEmpty());
}

void ProxyResolverTest::environmentWinsOverKdeConfig()
{
    const auto config = ProxyResolver::parseKioslaverc(realConfig());
    const auto proxy = ProxyResolver::resolve(
        QUrl(QStringLiteral("https://api.groq.com/openai/v1/audio/transcriptions")), config,
        QStringLiteral("http://env-proxy:9999"), QStringLiteral("http://env-proxy:9999"),
        QString());

    QCOMPARE(proxy.type(), QNetworkProxy::HttpProxy);
    QCOMPARE(proxy.hostName(), QStringLiteral("env-proxy"));
    QCOMPARE(proxy.port(), quint16(9999));
}

void ProxyResolverTest::fallsBackToKdeConfigWhenEnvEmpty()
{
    // This is the autostart scenario: no environment variable, because the
    // KDE session does not run .zshrc.
    const auto config = ProxyResolver::parseKioslaverc(realConfig());
    const auto proxy = ProxyResolver::resolve(
        QUrl(QStringLiteral("https://api.groq.com/openai/v1/audio/transcriptions")), config,
        QString(), QString(), QString());

    QCOMPARE(proxy.type(), QNetworkProxy::HttpProxy);
    QCOMPARE(proxy.hostName(), QStringLiteral("127.0.0.1"));
    QCOMPARE(proxy.port(), quint16(3128));
}

void ProxyResolverTest::honoursExclusions_data()
{
    QTest::addColumn<QString>("host");
    QTest::addColumn<bool>("excluded");

    QTest::newRow("localhost") << QStringLiteral("localhost") << true;
    QTest::newRow("local ip") << QStringLiteral("127.0.0.1") << true;
    QTest::newRow("domain suffix") << QStringLiteral("intra.detran.ce.gov.br") << true;
    QTest::newRow("external") << QStringLiteral("api.groq.com") << false;
    QTest::newRow("looks similar but is not") << QStringLiteral("detran.ce.gov.br.evil.com") << false;
}

void ProxyResolverTest::honoursExclusions()
{
    QFETCH(QString, host);
    QFETCH(bool, excluded);
    const auto config = ProxyResolver::parseKioslaverc(realConfig());
    QCOMPARE(ProxyResolver::isExcluded(host, config.noProxyFor), excluded);

    const auto proxy = ProxyResolver::resolve(
        QUrl(QStringLiteral("https://%1/x").arg(host)), config, QString(), QString(), QString());
    QCOMPARE(proxy.type() == QNetworkProxy::NoProxy, excluded);
}

void ProxyResolverTest::directWhenNothingConfigured()
{
    const auto proxy = ProxyResolver::resolve(QUrl(QStringLiteral("https://api.groq.com/x")),
                                              {}, QString(), QString(), QString());
    QCOMPARE(proxy.type(), QNetworkProxy::NoProxy);
}

QTEST_MAIN(ProxyResolverTest)
#include "ProxyResolverTest.moc"
