#pragma once

#include "ITranscriptionProvider.h"
#include "TranscriptionProfiles.h"

#include <QStringList>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;

namespace surr {

/**
 * Transcrição por um provedor da nuvem do catálogo (`TranscriptionProfiles`).
 *
 * Uma classe atende todos: o perfil diz o dialeto, o endereço, onde vai a
 * chave e o nome de cada campo. Regras que valem para todos:
 *
 *  - **A chave só viaja cifrada.** Com chave, `http://` só para o próprio
 *    computador (a regra do `LlmClient`). Redirecionamento só na mesma origem,
 *    para o cabeçalho da chave não seguir para outro host.
 *  - **O arquivo vai por último** no formulário: a xAI exige, os outros não se
 *    importam.
 *  - **Nada do ditado vai para o log**, nem a chave: só tamanhos e tempos.
 *  - **O próprio computador vai sem proxy:** o proxy da aplicação não alcança
 *    o loopback.
 *
 * Uma transcrição por vez, como manda o `ITranscriptionProvider`. Reconfigurar
 * (perfil, chave, modelo) vale para o próximo pedido, nunca para o que está em
 * andamento: o daemon reconfigura o mesmo objeto a cada recarga.
 */
class CloudProvider : public ITranscriptionProvider
{
    Q_OBJECT
public:
    CloudProvider(const TranscriptionProfile &profile, QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~CloudProvider() override;

    void setProfile(const TranscriptionProfile &profile);
    const TranscriptionProfile &profile() const;

    void setApiKey(const QString &key);
    bool hasApiKey() const;
    /// Endereço digitado pelo usuário, nos personalizados. Aceita o que se
    /// digita: sem esquema, com ou sem `/v1`, com barra sobrando.
    void setBaseUrl(const QString &baseUrl);
    QString baseUrl() const;
    /// Troca o endereço completo do pedido (testes).
    void setEndpoint(const QUrl &url);
    QUrl endpoint() const;
    /// Modelo escolhido; vazio = o padrão do perfil.
    void setModel(const QString &model);
    QString model() const;
    /**
     * O Vocabulário. @p text vai inteiro onde o provedor espera texto (`prompt`,
     * `hotwords`); @p terms, um a um, onde espera lista (`keyterm`,
     * `keywords[]`, `context_bias`…).
     */
    void setVocabulary(const QString &text, const QStringList &terms);
    /// Tempo máximo total da requisição. Padrão 90 s.
    void setTimeoutMs(int ms);

    QString id() const override;
    QString displayName() const override;
    bool isConfigured() const override;
    qint64 maxUploadBytes() const override;
    bool isBusy() const override;
    void transcribe(const QString &wavPath, const Options &options) override;
    void cancel() override;

    /// O que falta para transcrever, numa frase para a tela; vazio se nada.
    QString configurationProblem() const;

    static QString normalizeBaseUrl(const QString &input);
    /// A chave pode ir para @p url? Por https sempre; por http, só para o
    /// próprio computador.
    static bool keyMayTravel(const QUrl &url);
    /// O endereço do pedido de @p profile com o endereço digitado @p baseUrl.
    static QUrl endpointFor(const TranscriptionProfile &profile, const QString &baseUrl);
    /// O endereço da lista de modelos; inválido se o provedor não lista.
    static QUrl modelsUrl(const TranscriptionProfile &profile, const QString &baseUrl);
    /**
     * Lista os modelos de transcrição do provedor, filtrados pelo perfil e em
     * ordem. @p done é chamado uma vez só: com a lista, ou com o erro em
     * frase curta.
     */
    static void listModels(const TranscriptionProfile &profile, const QString &baseUrl, const QString &apiKey,
                           QNetworkAccessManager *nam, QObject *context,
                           std::function<void(const QStringList &, const QString &)> done);
    /// Os termos como o provedor aceita: sem quebra de linha nem os
    /// caracteres que OpenAI e ElevenLabs recusam, dentro do tamanho e da
    /// quantidade, sem repetição. Termo grande demais fica de fora em vez de
    /// cortado: pela metade, ele ensinaria a grafia errada.
    static QStringList sanitizeTerms(const QStringList &terms, int max, int maxChars = 0, int maxWords = 0);

private:
    void handleReply();
    void finishWithFailure(const TranscriptionFailure &failure);
    void cleanup();

    struct Private;
    Private *d;
};

} // namespace surr
