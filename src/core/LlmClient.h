#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>

class QJsonObject;
class QNetworkAccessManager;
class QNetworkRequest;

namespace surr {

/**
 * Perfil de um provedor de LLM (Apêndice B do plano 0.2). As diferenças entre
 * provedores — nome do campo de limite, cabeçalhos, como desligar o
 * raciocínio, formato da lista de modelos — moram aqui, como dado, e não em
 * `if` espalhado pelo cliente (decisão D8).
 */
struct LlmProfile {
    enum class Dialect { OpenAi, Anthropic };

    QString id;
    QString name;
    Dialect dialect = Dialect::OpenAi;
    QString baseUrl;           ///< vazio nos personalizados: o usuário digita
    bool needsKey = true;      ///< falso nos locais: a chave é opcional
    bool sendDummyKey = false; ///< Ollama ignora a chave, mas quer o cabeçalho
    QString maxTokensField = QStringLiteral("max_tokens");
    /// Campos extras no corpo, mesclados por cima (ex.: desligar raciocínio).
    QByteArray extraBodyJson;
    /// Cabeçalhos extras (ex.: OpenRouter).
    QList<QPair<QByteArray, QByteArray>> extraHeaders;
    QString defaultModel;      ///< vazio = o usuário escolhe; só a Anthropic tem um fixo
    /// Sugestão para o campo Modelo, medida com o surr e datada: só texto na
    /// tela, nunca usada sozinha (modelos mudam; ver defaultModel).
    QString modelHint;
    bool local = false;        ///< roda neste computador
    bool custom = false;       ///< endereço digitado pelo usuário
};

namespace LlmProfiles {
const QList<LlmProfile> &all();
const LlmProfile *find(const QString &id);
} // namespace LlmProfiles

struct LlmRequest {
    LlmProfile profile;
    QString baseUrl;      ///< vazio = o do perfil
    QString model;
    QString apiKey;
    QString systemPrompt; ///< a instrução: vai como mensagem de sistema
    QString transcript;   ///< o texto ditado: vai como dado, entre marcas
    int timeoutMs = 30'000;
};

struct LlmResult {
    bool ok = false;
    QString text;
    /// Código estável em falha: `not_configured`, `auth`, `http`, `network`,
    /// `timeout`, `connect_timeout`, `cancelled`, `refusal`, `truncated`,
    /// `empty`, `malformed`.
    QString code;
    QString detail;       ///< técnico, para log (nunca com o texto ditado)
    qint64 latencyMs = 0;
};

/**
 * Cliente de pós-processamento: OpenAI-compatível e Anthropic nativo.
 *
 * Regras (F8.1–F8.2):
 *  - prazo de conexão de 10 s e prazo total configurável (padrão 30 s);
 *    cancelável;
 *  - endereço de loopback (Ollama, LM Studio, llama.cpp…) ignora o proxy — o
 *    Handy mandava `localhost` para o proxy e o pós-processamento local
 *    falhava atrás dele;
 *  - a instrução vai como mensagem de sistema e a transcrição como dado
 *    delimitado (`<transcricao>…</transcricao>`): o Handy manda tudo numa
 *    mensagem só, o que facilita a fala do usuário ser lida como ordem;
 *  - raciocínio é removido em qualquer posição (`<think>` no texto,
 *    `reasoning_content` à parte); `content` é aceito como texto ou como lista
 *    de blocos;
 *  - Anthropic: `x-api-key`, `anthropic-version: 2026-10-21`, `system`,
 *    `messages`, `output_config.effort` baixo; nunca `temperature`, `top_p`,
 *    `top_k`, `thinking` nem *prefill*; só os blocos de texto são lidos;
 *    `stop_reason` de recusa ou de limite vira falha controlada;
 *  - servidor que recusa o `reasoning_effort` com HTTP 400 (Ollama de 0.11.5
 *    a 0.12.3) recebe o mesmo pedido mais uma vez, sem o campo, dentro do
 *    mesmo prazo.
 */
class LlmClient : public QObject
{
    Q_OBJECT
public:
    static constexpr int kConnectTimeoutMs = 10'000;
    static constexpr const char *kAnthropicVersion = "2026-10-21";

    explicit LlmClient(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~LlmClient() override;

    void setConnectTimeoutMs(int ms);

    void complete(const LlmRequest &request, std::function<void(const LlmResult &)> done);
    void cancel();
    bool isBusy() const;

    /// Lista os modelos do provedor. Falhar não impede digitar o nome à mão.
    void listModels(const LlmProfile &profile, const QString &baseUrl, const QString &apiKey,
                    std::function<void(const QStringList &models, const QString &error)> done);

    // --- expostos para os testes ---
    static QString stripReasoning(const QString &text);
    static QUrl endpoint(const LlmProfile &profile, const QString &baseUrl, const QString &path);
    static bool isLoopback(const QUrl &url);
    /// Limite de saída com folga: modelo que raciocina gasta desse limite e,
    /// apertado, devolve vazio.
    static int maxOutputTokens(const QString &transcript);

private:
    /// Manda o corpo pronto e lê a resposta; `budgetMs` é o prazo do pedido
    /// inteiro, contado desde o `complete`.
    void post(const QNetworkRequest &req, const QJsonObject &body, bool anthropic, int budgetMs);

    struct Private;
    Private *d;
};

} // namespace surr
