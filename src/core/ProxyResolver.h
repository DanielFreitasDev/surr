#pragma once

#include <QNetworkProxy>
#include <QNetworkProxyFactory>
#include <QStringList>
#include <QString>
#include <QUrl>

namespace surr {

/**
 * Discovers the proxy to use, in order: environment → KDE configuration.
 *
 * It exists because Qt alone only reads environment variables, and **KDE's
 * autostart does not load `.zshrc`**. On a network that requires a proxy, the
 * application works when launched from the terminal and fails when launched
 * by the session — exactly the case of this machine. Reading `kioslaverc`
 * closes that gap.
 *
 * The parsing function is pure so it can be tested without a network or a
 * session.
 */
class ProxyResolver
{
public:
    struct Config {
        bool useEnvironment = false; ///< kioslaverc ProxyType=4
        bool manual = false;         ///< kioslaverc ProxyType=1
        QString httpProxy;
        QString httpsProxy;
        QStringList noProxyFor;
    };

    /**
     * Parses the contents of a `kioslaverc`.
     *
     * KDE writes the address with a **space in place of the colon**
     * (`http://127.0.0.1 3128`), a format no URL parser accepts.
     */
    static Config parseKioslaverc(const QString &contents);

    /// Normalizes `http://host 3128` into `http://host:3128`.
    static QString normalizeProxyAddress(const QString &raw);

    /// True if @p host matches any entry of @p noProxyFor.
    static bool isExcluded(const QString &host, const QStringList &noProxyFor);

    /// Builds the QNetworkProxy for @p url. Empty = direct connection.
    static QNetworkProxy resolve(const QUrl &url, const Config &config,
                                 const QString &envHttpProxy,
                                 const QString &envHttpsProxy,
                                 const QString &envNoProxy);

    /// Reads the environment and the user's `kioslaverc` and applies it process-wide.
    static void applyToApplication();

    /// Path of the user's kioslaverc.
    static QString kioslavercPath();
};

} // namespace surr
