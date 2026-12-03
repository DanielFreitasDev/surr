#pragma once

#include "CloudProvider.h"

namespace surr {

/**
 * Servidor Whisper próprio (endereço informado pelo usuário): o
 * `CloudProvider` com a entrada `cepify` do catálogo.
 *
 * Dialeto compatível com a OpenAI em `<base>/v1/audio/transcriptions`,
 * autenticação `Bearer`, limite de 100 MB e 60 requisições por minuto.
 * Recebe o Vocabulário como `hotwords`, uma extensão deste servidor.
 *
 * Detalhe que a documentação do servidor marca como obrigatório: o
 * `User-Agent` precisa identificar o aplicativo. A proteção anti-bot da
 * Cloudflare na frente do serviço casa qualquer UA começando com `OpenAI/` e
 * devolve 403 antes de a requisição chegar à origem. O `CloudProvider` já
 * envia `surr/<versão>`.
 */
class CepifyProvider : public CloudProvider
{
    Q_OBJECT
public:
    static constexpr const char *kId = "cepify";
    static constexpr const char *kDefaultModel = "whisper-large-v3-turbo";

    explicit CepifyProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);

    /// URL de verificação de saúde (`GET <base>/health`).
    QUrl healthUrl() const;

    /// Normalização exposta para os testes.
    static QString normalizeBaseUrl(const QString &input);

    void setHotwords(const QString &hotwords);
};

} // namespace surr
