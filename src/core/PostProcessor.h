#pragma once

#include "LlmClient.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace surr {

/// Tudo o que o refinamento de um ditado precisa, já resolvido do surrrc e do
/// KWallet por quem chama.
struct PostProcessConfig {
    QString providerId;
    QString baseUrl;
    QString model;
    QString apiKey;
    QString promptName;
    QString promptText;
    QStringList terms;     ///< grafia fixa (Vocabulário + palavras personalizadas)
    QString replacements;  ///< as Substituições, mostradas ao LLM como erros já vistos
    int timeoutSeconds = 30;
    double minLengthRatio = 0.3;
    double maxLengthRatio = 3.0;
};

struct PostProcessOutcome {
    bool ok = false;
    QString text;          ///< o refinado, quando ok
    QString failure;       ///< código, quando não ok (nunca com texto)
    qint64 latencyMs = 0;
    QString model;         ///< o modelo efetivamente pedido
};

/**
 * O pós-processamento de um texto (F8.6): pede ao LLM e confere a resposta.
 *
 * **Falha, prazo estourado, resposta vazia ou de tamanho absurdo não entregam
 * nada**: o resultado vem com `ok = false`, e quem chama entrega o texto
 * original, com aviso. O refinamento nunca faz um ditado se perder.
 */
class PostProcessor : public QObject
{
    Q_OBJECT
public:
    explicit PostProcessor(QNetworkAccessManager *nam, QObject *parent = nullptr);

    void run(const PostProcessConfig &config, const QString &text,
             std::function<void(const PostProcessOutcome &)> done);
    void cancel();
    LlmClient *client() const { return m_client; }

    /// O aviso curto para a cápsula, pelo código da falha.
    static QString noticeFor(const QString &failure);

private:
    LlmClient *m_client;
};

} // namespace surr
