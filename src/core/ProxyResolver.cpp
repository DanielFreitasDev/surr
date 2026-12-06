#include "ProxyResolver.h"

#include "SurrDebug.h"

#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>

namespace surr {

QString ProxyResolver::normalizeProxyAddress(const QString &raw)
{
    QString value = raw.trimmed();
    if (value.isEmpty()) {
        return {};
    }
    // "http://127.0.0.1 3128" → "http://127.0.0.1:3128"
    static const QRegularExpression spacePort(QStringLiteral("\\s+(\\d{1,5})\\s*$"));
    const auto match = spacePort.match(value);
    if (match.hasMatch()) {
        value = value.left(match.capturedStart()) + QLatin1Char(':') + match.captured(1);
    }
    return value;
}

ProxyResolver::Config ProxyResolver::parseKioslaverc(const QString &contents)
{
    Config config;
    bool inSection = false;

    const auto lines = contents.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inSection = (line.compare(QStringLiteral("[Proxy Settings]"), Qt::CaseInsensitive) == 0);
            continue;
        }
        if (!inSection || line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }

        const int eq = line.indexOf(QLatin1Char('='));
        if (eq < 0) {
            continue;
        }
        const QString key = line.left(eq).trimmed();
        const QString value = line.mid(eq + 1).trimmed();

        if (key.compare(QStringLiteral("ProxyType"), Qt::CaseInsensitive) == 0) {
            // 1 = manual, 4 = use environment variables.
            config.manual = (value == QLatin1String("1"));
            config.useEnvironment = (value == QLatin1String("4"));
        } else if (key.compare(QStringLiteral("httpProxy"), Qt::CaseInsensitive) == 0) {
            config.httpProxy = normalizeProxyAddress(value);
        } else if (key.compare(QStringLiteral("httpsProxy"), Qt::CaseInsensitive) == 0) {
            config.httpsProxy = normalizeProxyAddress(value);
        } else if (key.compare(QStringLiteral("NoProxyFor"), Qt::CaseInsensitive) == 0) {
            config.noProxyFor = value.split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (QString &entry : config.noProxyFor) {
                entry = entry.trimmed();
            }
        }
    }
    return config;
}

bool ProxyResolver::isExcluded(const QString &host, const QStringList &noProxyFor)
{
    for (const QString &raw : noProxyFor) {
        const QString entry = raw.trimmed();
        if (entry.isEmpty()) {
            continue;
        }
        if (host.compare(entry, Qt::CaseInsensitive) == 0) {
            return true;
        }
        // ".example.com" covers "something.example.com".
        if (entry.startsWith(QLatin1Char('.')) && host.endsWith(entry, Qt::CaseInsensitive)) {
            return true;
        }
        // Entries with a mask (172.16.0.0/12) are not expanded here; the
        // literal prefix is enough and covers real kioslaverc usage.
        if (entry.contains(QLatin1Char('/'))) {
            const QString prefix = entry.section(QLatin1Char('/'), 0, 0);
            if (host == prefix) {
                return true;
            }
        }
    }
    return false;
}

QNetworkProxy ProxyResolver::resolve(const QUrl &url, const Config &config,
                                     const QString &envHttpProxy,
                                     const QString &envHttpsProxy,
                                     const QString &envNoProxy)
{
    const QString host = url.host();
    const bool secure = url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) == 0;

    // The environment takes precedence: whoever exported http_proxy meant it.
    QString address = secure ? envHttpsProxy : envHttpProxy;
    QStringList exclusions = envNoProxy.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (QString &e : exclusions) {
        e = e.trimmed();
    }

    if (address.isEmpty() && config.manual) {
        address = secure ? config.httpsProxy : config.httpProxy;
        if (address.isEmpty()) {
            address = config.httpProxy; // many setups only define http
        }
        exclusions = config.noProxyFor;
    }

    if (address.isEmpty() || isExcluded(host, exclusions)) {
        return QNetworkProxy(QNetworkProxy::NoProxy);
    }

    const QUrl proxyUrl(normalizeProxyAddress(address));
    if (!proxyUrl.isValid() || proxyUrl.host().isEmpty()) {
        return QNetworkProxy(QNetworkProxy::NoProxy);
    }

    QNetworkProxy proxy(QNetworkProxy::HttpProxy, proxyUrl.host(),
                        static_cast<quint16>(proxyUrl.port(3128)));
    if (!proxyUrl.userName().isEmpty()) {
        proxy.setUser(proxyUrl.userName());
        proxy.setPassword(proxyUrl.password());
    }
    return proxy;
}

QString ProxyResolver::kioslavercPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/kioslaverc");
}

void ProxyResolver::applyToApplication()
{
    Config config;
    QFile file(kioslavercPath());
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        config = parseKioslaverc(QString::fromUtf8(file.readAll()));
    }

    const QString envHttp = qEnvironmentVariable("http_proxy",
                                                 qEnvironmentVariable("HTTP_PROXY"));
    const QString envHttps = qEnvironmentVariable("https_proxy",
                                                  qEnvironmentVariable("HTTPS_PROXY"));
    const QString envNo = qEnvironmentVariable("no_proxy", qEnvironmentVariable("NO_PROXY"));

    // A sample query only to log what was decided; the QNetworkProxyFactory
    // makes the choice per request.
    class Factory : public QNetworkProxyFactory
    {
    public:
        Factory(Config c, QString h, QString s, QString n)
            : m_config(std::move(c)), m_http(std::move(h)), m_https(std::move(s)),
              m_no(std::move(n)) {}

        QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery &query) override
        {
            return {ProxyResolver::resolve(query.url(), m_config, m_http, m_https, m_no)};
        }

    private:
        Config m_config;
        QString m_http, m_https, m_no;
    };

    QNetworkProxyFactory::setApplicationProxyFactory(
        new Factory(config, envHttp, envHttps, envNo));

    const bool viaEnv = !envHttp.isEmpty() || !envHttps.isEmpty();
    qCInfo(SURR_NET) << "proxy:" << (viaEnv ? "from environment"
                                    : config.manual ? "from kioslaverc"
                                                    : "direct connection");
}

} // namespace surr
