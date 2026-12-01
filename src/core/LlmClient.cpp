#include "LlmClient.h"

#include "PromptLibrary.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>
#include <QUrlQuery>

#include <memory>

namespace surr {

namespace {
LlmProfile openAi(const char *id, const char *name, const char *base, const char *tokenField = "max_tokens")
{
    LlmProfile p;
    p.id = QString::fromLatin1(id);
    p.name = QString::fromUtf8(name);
    p.baseUrl = QString::fromLatin1(base);
    p.maxTokensField = QString::fromLatin1(tokenField);
    return p;
}
LlmProfile local(const char *id, const char *name, const char *base)
{
    LlmProfile p = openAi(id, name, base);
    p.needsKey = false;
    p.local = true;
    return p;
}

void mergeInto(QJsonObject &target, const QByteArray &json)
{
    if (json.isEmpty()) {
        return;
    }
    const QJsonObject extra = QJsonDocument::fromJson(json).object();
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        target.insert(it.key(), it.value());
    }
}
} // namespace

namespace LlmProfiles {

const QList<LlmProfile> &all()
{
    static const QList<LlmProfile> profiles = [] {
        QList<LlmProfile> l;
        l << openAi("openai", "OpenAI", "https://api.openai.com/v1", "max_completion_tokens");

        LlmProfile anthropic;
        anthropic.id = QStringLiteral("anthropic");
        anthropic.name = QStringLiteral("Anthropic (Claude)");
        anthropic.dialect = LlmProfile::Dialect::Anthropic;
        anthropic.baseUrl = QStringLiteral("https://api.anthropic.com/v1");
        // O modelo inicial é o único identificador fixo no código, como manda
        // a orientação oficial; a tela deixa trocar, e o claude-haiku-5-5 é a
        // opção rápida e barata.
        anthropic.defaultModel = QStringLiteral("claude-opus-5-5");
        l << anthropic;

        LlmProfile openRouter = openAi("openrouter", "OpenRouter", "https://openrouter.ai/api/v1");
        openRouter.extraHeaders = {{"HTTP-Referer", "https://github.com/DanielFreitasDev/surr"}, {"X-Title", "surr"}};
        l << openRouter;
        // Groq: raciocínio pode vir como <think> no texto (removido na volta).
        l << openAi("groq", "Groq", "https://api.groq.com/openai/v1", "max_completion_tokens");
        l << openAi("moonshot", "Moonshot (Kimi)", "https://api.moonshot.ai/v1", "max_completion_tokens");
        LlmProfile zai = openAi("zai", "Z.ai (GLM)", "https://api.z.ai/api/paas/v4");
        zai.extraBodyJson = R"({"thinking":{"type":"disabled"}})";
        l << zai;
        l << openAi("deepseek", "DeepSeek", "https://api.deepseek.com");
        l << openAi("gemini", "Google Gemini", "https://generativelanguage.googleapis.com/v1beta/openai");
        l << openAi("mistral", "Mistral", "https://api.mistral.ai/v1");
        l << openAi("xai", "xAI (Grok)", "https://api.x.ai/v1");
        l << openAi("cerebras", "Cerebras", "https://api.cerebras.ai/v1");
        l << openAi("together", "Together", "https://api.together.ai/v1");

        LlmProfile ollama = local("ollama", "Ollama (local)", "http://localhost:11434/v1");
        ollama.sendDummyKey = true;
        l << ollama;
        l << local("lmstudio", "LM Studio (local)", "http://localhost:1234/v1");
        LlmProfile llamacpp = local("llamacpp", "llama.cpp (local)", "http://localhost:8080/v1");
        llamacpp.extraBodyJson = R"({"chat_template_kwargs":{"enable_thinking":false}})";
        l << llamacpp;
        l << local("vllm", "vLLM (local)", "http://localhost:8000/v1");
        LlmProfile jan = local("jan", "Jan (local)", "http://127.0.0.1:1337/v1");
        l << jan;

        LlmProfile customOpenAi = openAi("custom-openai", "Personalizado (compatível com OpenAI)", "");
        customOpenAi.custom = true;
        customOpenAi.needsKey = false;
        l << customOpenAi;
        LlmProfile customAnthropic = anthropic;
        customAnthropic.id = QStringLiteral("custom-anthropic");
        customAnthropic.name = QStringLiteral("Personalizado (formato Anthropic)");
        customAnthropic.baseUrl.clear();
        customAnthropic.defaultModel.clear();
        customAnthropic.custom = true;
        l << customAnthropic;
        return l;
    }();
    return profiles;
}

const LlmProfile *find(const QString &id)
{
    for (const LlmProfile &p : all()) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

} // namespace LlmProfiles

struct LlmClient::Private {
    QNetworkAccessManager *nam = nullptr;
    /// Sem proxy, para os servidores locais: o proxy da aplicação não alcança
    /// o loopback deste computador.
    QNetworkAccessManager *direct = nullptr;
    QPointer<QNetworkReply> reply;
    QTimer *total = nullptr;
    QTimer *connect = nullptr;
    int connectTimeoutMs = kConnectTimeoutMs;
    QString abortCode;
    std::function<void(const LlmResult &)> done;
    QElapsedTimer clock;
};

LlmClient::LlmClient(QNetworkAccessManager *nam, QObject *parent) : QObject(parent), d(new Private)
{
    d->nam = nam;
    d->direct = new QNetworkAccessManager(this);
    d->direct->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    d->total = new QTimer(this);
    d->total->setSingleShot(true);
    d->connect = new QTimer(this);
    d->connect->setSingleShot(true);
    QObject::connect(d->total, &QTimer::timeout, this, [this] {
        if (d->reply) {
            d->abortCode = QStringLiteral("timeout");
            d->reply->abort();
        }
    });
    QObject::connect(d->connect, &QTimer::timeout, this, [this] {
        if (d->reply) {
            d->abortCode = QStringLiteral("connect_timeout");
            d->reply->abort();
        }
    });
}

LlmClient::~LlmClient()
{
    if (d->reply) {
        d->reply->disconnect(this);
        d->reply->abort();
    }
    delete d;
}

void LlmClient::setConnectTimeoutMs(int ms) { d->connectTimeoutMs = ms; }
bool LlmClient::isBusy() const { return !d->reply.isNull(); }

QString LlmClient::stripReasoning(const QString &text)
{
    QString out = text;
    // Bloco fechado em qualquer posição.
    static const QRegularExpression closed(QStringLiteral("<think(?:ing)?>.*?</think(?:ing)?>"),
                                           QRegularExpression::DotMatchesEverythingOption
                                               | QRegularExpression::CaseInsensitiveOption);
    out.remove(closed);
    // Fechamento sem abertura (o provedor cortou o começo): some tudo antes.
    static const QRegularExpression orphanClose(QStringLiteral("^.*?</think(?:ing)?>"),
                                                QRegularExpression::DotMatchesEverythingOption
                                                    | QRegularExpression::CaseInsensitiveOption);
    out.remove(orphanClose);
    // Abertura sem fechamento (o limite cortou o raciocínio): não há resposta.
    static const QRegularExpression orphanOpen(QStringLiteral("<think(?:ing)?>.*$"),
                                               QRegularExpression::DotMatchesEverythingOption
                                                   | QRegularExpression::CaseInsensitiveOption);
    out.remove(orphanOpen);
    return out.trimmed();
}

QUrl LlmClient::endpoint(const LlmProfile &profile, const QString &baseUrl, const QString &path)
{
    QString base = (baseUrl.trimmed().isEmpty() ? profile.baseUrl : baseUrl.trimmed());
    while (base.endsWith(QLatin1Char('/'))) {
        base.chop(1);
    }
    return QUrl(base + path);
}

bool LlmClient::isLoopback(const QUrl &url)
{
    const QString host = url.host();
    if (host == QLatin1String("localhost") || host.endsWith(QLatin1String(".localhost"))) {
        return true;
    }
    const QHostAddress addr(host);
    return !addr.isNull() && addr.isLoopback();
}

int LlmClient::maxOutputTokens(const QString &transcript)
{
    // ~4 caracteres por token; a resposta tem o tamanho da entrada, com folga
    // larga para quem raciocina antes de responder: o qwen3:4b gastou ~700
    // tokens pensando numa frase de 12 palavras, e com 1024 de limite voltou
    // cortado e vazio (medido).
    // Teto de 8192: DeepSeek e parte dos modelos da Groq recusam mais que isso
    // com HTTP 400, e o ditado perderia o refinamento à toa (revisão da 0.2).
    return qBound(4096, int(transcript.size() / 2) + 4096, 8192);
}

void LlmClient::complete(const LlmRequest &request, std::function<void(const LlmResult &)> done)
{
    // Um pedido novo substitui o anterior sem chamar o callback dele: quem
    // pediu de novo já não espera aquela resposta (a página "Testar" via o
    // primeiro "cancelado" apagar o estado do segundo — revisão da 0.2).
    d->done = nullptr;
    cancel();
    const LlmProfile &p = request.profile;
    const bool anthropic = p.dialect == LlmProfile::Dialect::Anthropic;
    const QString model = request.model.isEmpty() ? p.defaultModel : request.model;
    const QUrl url = endpoint(p, request.baseUrl, anthropic ? QStringLiteral("/messages") : QStringLiteral("/chat/completions"));
    LlmResult fail;
    if (model.isEmpty() || !url.isValid() || url.host().isEmpty()
        || (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))
        || (p.needsKey && request.apiKey.isEmpty())) {
        fail.code = QStringLiteral("not_configured");
        done(fail);
        return;
    }
    // Chave nunca vai em texto puro para outro computador: um "http://" digitado
    // por engano no endereço mandaria a chave aberta pela rede (revisão da 0.2).
    if (!request.apiKey.isEmpty() && url.scheme() == QLatin1String("http") && !isLoopback(url)) {
        fail.code = QStringLiteral("insecure");
        done(fail);
        return;
    }

    const QString user = PromptLibrary::userMessage(request.transcript);
    QJsonObject body;
    body.insert(QStringLiteral("model"), model);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArray("application/json"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray("surr/" SURR_VERSION_STRING));
    // Redirecionamento só no mesmo host: o cabeçalho com a chave não segue
    // para outro servidor.
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    if (anthropic) {
        // Só o que a API atual aceita; nada de temperature/top_p/top_k/thinking
        // (400 nesta versão) e nada de prefill. Raciocínio fica no esforço baixo.
        body.insert(QStringLiteral("max_tokens"), maxOutputTokens(request.transcript));
        body.insert(QStringLiteral("system"), request.systemPrompt);
        body.insert(QStringLiteral("messages"),
                    QJsonArray{QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                                           {QStringLiteral("content"), user}}});
        body.insert(QStringLiteral("output_config"), QJsonObject{{QStringLiteral("effort"), QStringLiteral("low")}});
        req.setRawHeader("x-api-key", request.apiKey.toUtf8());
        req.setRawHeader("anthropic-version", kAnthropicVersion);
    } else {
        body.insert(p.maxTokensField, maxOutputTokens(request.transcript));
        body.insert(QStringLiteral("messages"),
                    QJsonArray{QJsonObject{{QStringLiteral("role"), QStringLiteral("system")},
                                           {QStringLiteral("content"), request.systemPrompt}},
                               QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                                           {QStringLiteral("content"), user}}});
        mergeInto(body, p.extraBodyJson);
        QString key = request.apiKey;
        if (key.isEmpty() && p.sendDummyKey) {
            key = QStringLiteral("surr");
        }
        // Sem chave, sem cabeçalho (o Jan recusa um Bearer vazio).
        if (!key.isEmpty()) {
            req.setRawHeader("Authorization", "Bearer " + key.toUtf8());
        }
        for (const auto &[name, value] : p.extraHeaders) {
            req.setRawHeader(name, value);
        }
    }

    d->done = std::move(done);
    d->abortCode.clear();
    d->clock.start();
    QNetworkAccessManager *nam = isLoopback(url) ? d->direct : d->nam;
    QNetworkReply *reply = nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    d->reply = reply;
    d->connect->start(d->connectTimeoutMs);
    d->total->start(qMax(1000, request.timeoutMs));
    // O prazo de conexão vale até o pedido sair inteiro. Até os cabeçalhos
    // da resposta seria errado: modelo que pensa antes de responder (qwen3 no
    // Ollama) só manda cabeçalho no fim, e estourava os 10 s (medido).
    QObject::connect(reply, &QNetworkReply::requestSent, this, [this] { d->connect->stop(); });
    QObject::connect(reply, &QNetworkReply::metaDataChanged, this, [this] { d->connect->stop(); });
    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, anthropic] {
        reply->deleteLater();
        if (d->reply != reply) {
            return;
        }
        d->reply = nullptr;
        d->connect->stop();
        d->total->stop();
        LlmResult r;
        r.latencyMs = d->clock.elapsed();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // Resposta abortada (prazo) não tem o que ler.
        const QByteArray data = d->abortCode.isEmpty() ? reply->readAll() : QByteArray();
        auto finish = [this](LlmResult res) {
            auto cb = std::move(d->done);
            d->done = nullptr;
            if (!res.ok) {
                qCWarning(SURR_NET) << "pós-processamento falhou:" << res.code << res.detail;
            }
            if (cb) {
                cb(res);
            }
        };
        if (!d->abortCode.isEmpty()) {
            r.code = d->abortCode;
            finish(r);
            return;
        }
        if (reply->error() != QNetworkReply::NoError && status == 0) {
            r.code = QStringLiteral("network");
            r.detail = reply->errorString();
            finish(r);
            return;
        }
        if (status == 401 || status == 403) {
            r.code = QStringLiteral("auth");
            r.detail = QStringLiteral("HTTP %1").arg(status);
            finish(r);
            return;
        }
        if (status < 200 || status >= 300) {
            r.code = QStringLiteral("http");
            r.detail = QStringLiteral("HTTP %1").arg(status);
            finish(r);
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(data).object();
        QString text;
        if (anthropic) {
            const QString stop = root.value(QStringLiteral("stop_reason")).toString();
            if (stop == QLatin1String("refusal")) {
                r.code = QStringLiteral("refusal");
                finish(r);
                return;
            }
            if (stop == QLatin1String("max_tokens")) {
                r.code = QStringLiteral("truncated");
                finish(r);
                return;
            }
            // Só os blocos de texto: os de pensamento ficam de fora.
            for (const auto &v : root.value(QStringLiteral("content")).toArray()) {
                const QJsonObject b = v.toObject();
                if (b.value(QStringLiteral("type")).toString() == QLatin1String("text")) {
                    text += b.value(QStringLiteral("text")).toString();
                }
            }
        } else {
            const QJsonObject choice = root.value(QStringLiteral("choices")).toArray().first().toObject();
            if (choice.value(QStringLiteral("finish_reason")).toString() == QLatin1String("length")) {
                r.code = QStringLiteral("truncated");
                finish(r);
                return;
            }
            const QJsonValue content = choice.value(QStringLiteral("message")).toObject().value(QStringLiteral("content"));
            if (content.isString()) {
                text = content.toString();
            } else if (content.isArray()) {
                // Mistral e outros: lista de blocos; só os de texto contam.
                for (const auto &v : content.toArray()) {
                    const QJsonObject b = v.toObject();
                    const QString type = b.value(QStringLiteral("type")).toString();
                    if (type == QLatin1String("text") || type.isEmpty()) {
                        text += b.value(QStringLiteral("text")).toString();
                    }
                }
            } else if (!root.contains(QStringLiteral("choices"))) {
                r.code = QStringLiteral("malformed");
                finish(r);
                return;
            }
            // `reasoning_content` (Moonshot, DeepSeek) é ignorado de propósito.
        }
        text = stripReasoning(text);
        // Modelo pequeno às vezes devolve a transcrição ainda entre as marcas
        // do pedido: elas nunca vão para o texto colado.
        text = text.trimmed();
        if (text.startsWith(QLatin1String("<transcricao>"))) {
            text.remove(0, int(qstrlen("<transcricao>")));
        }
        if (text.endsWith(QLatin1String("</transcricao>"))) {
            text.chop(int(qstrlen("</transcricao>")));
        }
        text = text.trimmed();
        if (text.isEmpty()) {
            r.code = QStringLiteral("empty");
            finish(r);
            return;
        }
        r.ok = true;
        r.text = text;
        finish(r);
    });
}

void LlmClient::cancel()
{
    if (!d->reply) {
        return;
    }
    QNetworkReply *reply = d->reply;
    d->reply = nullptr;
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
    d->connect->stop();
    d->total->stop();
    auto cb = std::move(d->done);
    d->done = nullptr;
    if (cb) {
        LlmResult r;
        r.code = QStringLiteral("cancelled");
        cb(r);
    }
}

void LlmClient::listModels(const LlmProfile &profile, const QString &baseUrl, const QString &apiKey,
                           std::function<void(const QStringList &, const QString &)> done)
{
    const bool anthropic = profile.dialect == LlmProfile::Dialect::Anthropic;
    auto models = std::make_shared<QStringList>();
    auto fetch = std::make_shared<std::function<void(const QString &)>>();
    QPointer<LlmClient> self(this);
    *fetch = [self, profile, baseUrl, apiKey, anthropic, models, fetch, done](const QString &afterId) {
        if (!self) {
            return;
        }
        QUrl url = endpoint(profile, baseUrl, QStringLiteral("/models"));
        if (anthropic) {
            QUrlQuery q;
            q.addQueryItem(QStringLiteral("limit"), QStringLiteral("100"));
            if (!afterId.isEmpty()) {
                q.addQueryItem(QStringLiteral("after_id"), afterId);
            }
            url.setQuery(q);
        }
        if (!apiKey.isEmpty() && url.scheme() == QLatin1String("http") && !isLoopback(url)) {
            // Copiar antes de soltar o laço: `*fetch = nullptr` destrói esta
            // mesma função, com o que ela capturou (revisão da 0.2).
            const auto finish = done;
            const auto found = models;
            *fetch = nullptr;
            finish(*found, QStringLiteral("endereço sem https: a chave não é enviada"));
            return;
        }
        QNetworkRequest req(url);
        req.setTransferTimeout(15'000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
        if (anthropic) {
            req.setRawHeader("x-api-key", apiKey.toUtf8());
            req.setRawHeader("anthropic-version", kAnthropicVersion);
        } else if (!apiKey.isEmpty() || profile.sendDummyKey) {
            req.setRawHeader("Authorization", "Bearer " + (apiKey.isEmpty() ? QByteArray("surr") : apiKey.toUtf8()));
        }
        QNetworkAccessManager *nam = isLoopback(url) ? self->d->direct : self->d->nam;
        QNetworkReply *reply = nam->get(req);
        QObject::connect(reply, &QNetworkReply::finished, self, [reply, anthropic, models, fetch, done, afterId] {
            reply->deleteLater();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status < 200 || status >= 300) {
                *fetch = nullptr; // desfaz a referência circular do laço de páginas
                done(*models, status ? QStringLiteral("HTTP %1").arg(status) : reply->errorString());
                return;
            }
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            // OpenAI e quase todos: {"data":[{"id":…}]}; Together: lista pura.
            const QJsonArray list = doc.isArray() ? doc.array() : doc.object().value(QStringLiteral("data")).toArray();
            for (const auto &v : list) {
                const QString id = v.toObject().value(QStringLiteral("id")).toString();
                if (!id.isEmpty()) {
                    models->append(id);
                }
            }
            // Paginação com limite: um servidor que sempre diz "há mais" (ou
            // repete o mesmo last_id) não prende o surr num laço sem fim.
            const QString lastId = doc.object().value(QStringLiteral("last_id")).toString();
            if (anthropic && doc.object().value(QStringLiteral("has_more")).toBool() && !lastId.isEmpty()
                && lastId != afterId && models->size() < 5000) {
                (*fetch)(lastId);
                return;
            }
            *fetch = nullptr;
            done(*models, QString());
        });
    };
    (*fetch)(QString());
}

} // namespace surr
