#include "CepifyProvider.h"

namespace surr {

CepifyProvider::CepifyProvider(QNetworkAccessManager *nam, QObject *parent)
    : CloudProvider(TranscriptionProfiles::get(QString::fromLatin1(kId)), nam, parent)
{
    // Sem endereço padrão de propósito: o servidor é de cada um, e o código
    // é público. Sem base, o endpoint fica inválido e isConfigured() é false.
}

QString CepifyProvider::normalizeBaseUrl(const QString &input) { return CloudProvider::normalizeBaseUrl(input); }

QUrl CepifyProvider::healthUrl() const
{
    return baseUrl().isEmpty() ? QUrl() : QUrl(baseUrl() + QStringLiteral("/health"));
}

void CepifyProvider::setHotwords(const QString &hotwords) { setVocabulary(hotwords, {}); }

} // namespace surr
