#include "CepifyProvider.h"

namespace surr {

CepifyProvider::CepifyProvider(QNetworkAccessManager *nam, QObject *parent)
    : CloudProvider(TranscriptionProfiles::get(QString::fromLatin1(kId)), nam, parent)
{
    // No default address on purpose: the server belongs to each user, and the
    // code is public. Without a base, the endpoint is invalid and
    // isConfigured() is false.
}

QString CepifyProvider::normalizeBaseUrl(const QString &input) { return CloudProvider::normalizeBaseUrl(input); }

QUrl CepifyProvider::healthUrl() const
{
    return baseUrl().isEmpty() ? QUrl() : QUrl(baseUrl() + QStringLiteral("/health"));
}

void CepifyProvider::setHotwords(const QString &hotwords) { setVocabulary(hotwords, {}); }

} // namespace surr
