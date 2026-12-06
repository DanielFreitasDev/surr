#pragma once

#include "CloudProvider.h"

namespace surr {

/**
 * Own Whisper server (address supplied by the user): the `CloudProvider`
 * with the `cepify` catalog entry.
 *
 * OpenAI-compatible dialect at `<base>/v1/audio/transcriptions`, `Bearer`
 * authentication, 100 MB limit and 60 requests per minute. It receives the
 * Vocabulary as `hotwords`, an extension of this server.
 *
 * A detail the server documentation marks as mandatory: the `User-Agent`
 * must identify the application. The Cloudflare anti-bot protection in front
 * of the service matches any UA starting with `OpenAI/` and returns 403
 * before the request reaches the origin. `CloudProvider` already sends
 * `surr/<version>`.
 */
class CepifyProvider : public CloudProvider
{
    Q_OBJECT
public:
    static constexpr const char *kId = "cepify";
    static constexpr const char *kDefaultModel = "whisper-large-v3-turbo";

    explicit CepifyProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);

    /// Health-check URL (`GET <base>/health`).
    QUrl healthUrl() const;

    /// Normalization exposed for tests.
    static QString normalizeBaseUrl(const QString &input);

    void setHotwords(const QString &hotwords);
};

} // namespace surr
