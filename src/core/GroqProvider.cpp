#include "GroqProvider.h"

namespace surr {

GroqProvider::GroqProvider(QNetworkAccessManager *nam, QObject *parent)
    : CloudProvider(TranscriptionProfiles::get(QString::fromLatin1(kId)), nam, parent)
{
}

QUrl GroqProvider::defaultEndpoint()
{
    return endpointFor(TranscriptionProfiles::get(QString::fromLatin1(kId)), QString());
}

void GroqProvider::setDeveloperTier(bool enabled) { m_developerTier = enabled; }

qint64 GroqProvider::maxUploadBytes() const
{
    return m_developerTier ? 100LL * 1024 * 1024 : CloudProvider::maxUploadBytes();
}

} // namespace surr
