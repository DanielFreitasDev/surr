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
 * Profile of an LLM provider (Appendix B of the 0.2 plan). The differences
 * between providers — name of the limit field, headers, how to turn reasoning
 * off, format of the model list — live here, as data, and not in `if`s
 * scattered through the client (decision D8).
 */
struct LlmProfile {
    enum class Dialect { OpenAi, Anthropic };

    QString id;
    QString name;
    Dialect dialect = Dialect::OpenAi;
    QString baseUrl;           ///< empty for custom providers: the user types it
    bool needsKey = true;      ///< false for local ones: the key is optional
    bool sendDummyKey = false; ///< Ollama ignores the key, but wants the header
    QString maxTokensField = QStringLiteral("max_tokens");
    /// Extra fields in the body, merged on top (e.g. turning reasoning off).
    QByteArray extraBodyJson;
    /// Extra headers (e.g. OpenRouter).
    QList<QPair<QByteArray, QByteArray>> extraHeaders;
    QString defaultModel;      ///< empty = the user chooses; only Anthropic has a fixed one
    /// Suggestion for the Model field, measured with surr and dated: only text
    /// on screen, never used on its own (models change; see defaultModel).
    QString modelHint;
    bool local = false;        ///< runs on this computer
    bool custom = false;       ///< address typed by the user
};

namespace LlmProfiles {
const QList<LlmProfile> &all();
const LlmProfile *find(const QString &id);
} // namespace LlmProfiles

struct LlmRequest {
    LlmProfile profile;
    QString baseUrl;      ///< empty = the profile's
    QString model;
    QString apiKey;
    QString systemPrompt; ///< the instruction: goes as the system message
    QString transcript;   ///< the dictated text: goes as data, between markers
    int timeoutMs = 30'000;
};

struct LlmResult {
    bool ok = false;
    QString text;
    /// Stable code on failure: `not_configured`, `auth`, `http`, `network`,
    /// `timeout`, `connect_timeout`, `cancelled`, `refusal`, `truncated`,
    /// `empty`, `malformed`.
    QString code;
    QString detail;       ///< technical, for the log (never with the dictated text)
    qint64 latencyMs = 0;
};

/**
 * Post-processing client: OpenAI-compatible and native Anthropic.
 *
 * Rules (F8.1–F8.2):
 *  - connect timeout of 10 s and a configurable total timeout (default 30 s);
 *    cancellable;
 *  - a loopback address (Ollama, LM Studio, llama.cpp…) bypasses the proxy —
 *    Handy sent `localhost` to the proxy and local post-processing failed
 *    behind it;
 *  - the instruction goes as the system message and the transcript as
 *    delimited data (`<transcricao>…</transcricao>`): Handy sends everything
 *    in a single message, which makes it easier for the user's speech to be
 *    read as an order;
 *  - reasoning is removed from any position (`<think>` in the text,
 *    `reasoning_content` on its own); `content` is accepted as text or as a
 *    list of blocks;
 *  - Anthropic: `x-api-key`, `anthropic-version: 2026-10-21`, `system`,
 *    `messages`, low `output_config.effort`; never `temperature`, `top_p`,
 *    `top_k`, `thinking` or *prefill*; only the text blocks are read;
 *    a refusal or limit `stop_reason` becomes a controlled failure;
 *  - a server that refuses `reasoning_effort` with HTTP 400 (Ollama 0.11.5
 *    to 0.12.3) gets the same request once more, without the field, within
 *    the same timeout.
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

    /// Lists the provider's models. Failing does not prevent typing the name by hand.
    void listModels(const LlmProfile &profile, const QString &baseUrl, const QString &apiKey,
                    std::function<void(const QStringList &models, const QString &error)> done);

    // --- exposed for the tests ---
    static QString stripReasoning(const QString &text);
    static QUrl endpoint(const LlmProfile &profile, const QString &baseUrl, const QString &path);
    static bool isLoopback(const QUrl &url);
    /// Output limit with headroom: a model that reasons spends from this limit
    /// and, if it is tight, returns empty.
    static int maxOutputTokens(const QString &transcript);

private:
    /// Sends the ready body and reads the response; `budgetMs` is the deadline
    /// for the whole request, counted from `complete`.
    void post(const QNetworkRequest &req, const QJsonObject &body, bool anthropic, int budgetMs);

    struct Private;
    Private *d;
};

} // namespace surr
