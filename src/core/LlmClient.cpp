#include "LlmClient.h"

#include "PromptLibrary.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <KLocalizedString>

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

/// Ollama 0.11.5 to 0.12.3 (August and September 2025) already reads
/// `reasoning_effort`, but passes "none" along as text, and the validation
/// only accepts "high", "medium" and "low": HTTP 400 with `invalid think
/// value: "none" (must be "high", "medium", "low", true, or false)`, on any
/// model. From 0.12.4 on, "none" becomes `false` and turns reasoning off.
/// Source: Ollama (`openai/openai.go` and `api/types.go` at tags v0.11.4,
/// v0.11.5, v0.12.3 and v0.12.4) and the 0.12.3 binary, on 2026-12-01
/// (ACHADOS §19). Anyone who stayed on one of those versions gets the same
/// request without the field, as up to 0.4: post-processing stays the same as
/// before.
bool refusedReasoningField(int status, const QByteArray &reply, const QJsonObject &body)
{
    return status == 400 && body.contains(QStringLiteral("reasoning_effort"))
        && (reply.contains("think value") || reply.contains("reasoning_effort"));
}

// The few profile fields that are shown on screen. The list below is built
// once, but the interface language can change while the app runs, so these
// fields are refreshed in place (the elements never move: `find()` hands out
// pointers into the list).
void localize(QList<LlmProfile> &profiles)
{
    for (LlmProfile &p : profiles) {
        if (p.id == QLatin1String("custom-openai")) {
            p.name = i18nc("@item:inlistbox LLM provider", "Custom (OpenAI-compatible)");
        } else if (p.id == QLatin1String("custom-anthropic")) {
            p.name = i18nc("@item:inlistbox LLM provider", "Custom (Anthropic format)");
        } else if (p.id == QLatin1String("ollama")) {
            p.modelHint = i18n(
                "Suggestion measured with surr: surr-ditado:e2b, trained on surr's built-in prompts, on the "
                "GPU or on the CPU alone (install it with the button below). General models, also measured: "
                "gemma4:12b-it-qat with a GPU of 10 GB or more; nemotron-3.5-bolt:e4b with a smaller GPU or "
                "the CPU alone (download it with ollama pull).");
        }
    }
}
} // namespace

namespace LlmProfiles {

const QList<LlmProfile> &all()
{
    static QList<LlmProfile> profiles = [] {
        QList<LlmProfile> l;
        l << openAi("openai", "OpenAI", "https://api.openai.com/v1", "max_completion_tokens");

        LlmProfile anthropic;
        anthropic.id = QStringLiteral("anthropic");
        anthropic.name = QStringLiteral("Anthropic (Claude)");
        anthropic.dialect = LlmProfile::Dialect::Anthropic;
        anthropic.baseUrl = QStringLiteral("https://api.anthropic.com/v1");
        // The initial model is the only fixed identifier in the code, as the
        // official guidance requires; the screen lets the user change it, and
        // claude-haiku-5-5 is the fast, cheap option.
        anthropic.defaultModel = QStringLiteral("claude-opus-5-5");
        l << anthropic;

        LlmProfile openRouter = openAi("openrouter", "OpenRouter", "https://openrouter.ai/api/v1");
        openRouter.extraHeaders = {{"HTTP-Referer", "https://github.com/DanielFreitasDev/surr"}, {"X-Title", "surr"}};
        l << openRouter;
        // Groq: reasoning may come as <think> in the text (removed on the way back).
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
        // Reasoning off and temperature 0, measured with surr on 2026-12-01
        // (53 cases of the natural dictation prompt, RTX 3060; ACHADOS §19):
        //  - Many small 2026 models think by default (qwen3.5, gemma4:12b,
        //    granite4.2, nemotron-3-nano, mimo-v2.6, ornith-1.5): from 1.4 to
        //    60 s per dictation, or the reasoning used up the limit and the
        //    answer came back empty. With "none", from 0.2 to 0.9 s, on
        //    Ollama 0.33.2 and 0.40.19. For the ones that do not think
        //    (gemma4:e4b, nemotron-3.5-bolt, ministral-3), nothing changes.
        //    "think": false is ignored by the compatible API. The 2025 qwen3
        //    keeps thinking, but closes the reasoning with </think> in the
        //    text, which stripReasoning removes: as slow as before, never
        //    worse. Ollama 0.11.5 to 0.12.3 refuses "none" (see
        //    refusedReasoningField).
        //  - Without a temperature in the request, Ollama uses 1.0 (up to
        //    0.40.13) or the model's factory default: on qwen3.5, 1.0 with a
        //    presence penalty of 1.5, which pushes the model to swap words.
        //    With 0 and no penalty, qwen3.5:4b went from 43 to 48 correct
        //    cases and qwen3.5:9b from 46 to 48; no model got worse beyond
        //    the variation between repeats.
        ollama.extraBodyJson = R"({"reasoning_effort":"none","temperature":0,"presence_penalty":0})";
        // The best of 21 local models measured with surr on 2026-12-01
        // (ACHADOS §19): on the RTX 3060, gemma4:12b got 52 of 53 cases right
        // in 0.9 s (7.6 GiB of VRAM); on the Ryzen 5 4600G, nemotron-3.5-bolt
        // got 49 right in 2.4 s per dictation (8.1 GiB of RAM). On 2026-12-02
        // (ACHADOS §21), the Gemma 4 E2B fine-tuned for surr got 52 right in
        // 0.17 s on the GPU (1.6 GiB of VRAM) and in 1.0 s on the CPU alone
        // (3.5 GiB of RAM), and 45 of 50 on the blind test, like gemma4:12b;
        // on the other built-in prompts, 26 of 26, also like it. Better than
        // nemotron in accuracy, time and memory. With a user-written prompt it
        // was not measured: the two general models stay in the suggestion.
        // Since 0.6 the E2B is installed by the page's button. Text on screen
        // only: it never becomes the default, because models change.
        // The text itself is set by localize(), at the end of this lambda.
        l << ollama;
        l << local("lmstudio", "LM Studio (local)", "http://localhost:1234/v1");
        LlmProfile llamacpp = local("llamacpp", "llama.cpp (local)", "http://localhost:8080/v1");
        // Temperature 0 for the same reason as Ollama: on llama-server b12909,
        // with the same files, qwen3.5:4b went from 44 to 48 correct cases and
        // ornith-1.5:9b from 50 to 51; gemma4:12b stayed at 52 (ACHADOS §19).
        // enable_thinking=false turned reasoning off for all three.
        llamacpp.extraBodyJson = R"({"chat_template_kwargs":{"enable_thinking":false},"temperature":0,"presence_penalty":0})";
        l << llamacpp;
        l << local("vllm", "vLLM (local)", "http://localhost:8000/v1");
        LlmProfile jan = local("jan", "Jan (local)", "http://127.0.0.1:1337/v1");
        l << jan;

        LlmProfile customOpenAi = openAi("custom-openai", "Custom (OpenAI-compatible)", "");
        customOpenAi.custom = true;
        customOpenAi.needsKey = false;
        l << customOpenAi;
        LlmProfile customAnthropic = anthropic;
        customAnthropic.id = QStringLiteral("custom-anthropic");
        customAnthropic.name = QStringLiteral("Custom (Anthropic format)");
        customAnthropic.baseUrl.clear();
        customAnthropic.defaultModel.clear();
        customAnthropic.custom = true;
        l << customAnthropic;
        localize(l);
        return l;
    }();
    // The language may have changed since the list was built.
    static QStringList builtFor = KLocalizedString::languages();
    if (const QStringList now = KLocalizedString::languages(); now != builtFor) {
        builtFor = now;
        localize(profiles);
    }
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
    /// No proxy, for local servers: the application proxy does not reach this
    /// computer's loopback.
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
    // A closed block in any position.
    static const QRegularExpression closed(QStringLiteral("<think(?:ing)?>.*?</think(?:ing)?>"),
                                           QRegularExpression::DotMatchesEverythingOption
                                               | QRegularExpression::CaseInsensitiveOption);
    out.remove(closed);
    // A closing tag with no opening (the provider cut the start): drop everything before it.
    static const QRegularExpression orphanClose(QStringLiteral("^.*?</think(?:ing)?>"),
                                                QRegularExpression::DotMatchesEverythingOption
                                                    | QRegularExpression::CaseInsensitiveOption);
    out.remove(orphanClose);
    // An opening tag with no closing (the limit cut the reasoning): there is no answer.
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
    // ~4 characters per token; the answer is as long as the input, with ample
    // headroom for models that reason before answering: qwen3:4b spent ~700
    // tokens thinking about a 12-word sentence, and with a limit of 1024 it
    // came back cut off and empty (measured).
    // Cap of 8192: DeepSeek and some Groq models refuse more than that with
    // HTTP 400, and the dictation would lose its refinement for nothing (0.2
    // review).
    return qBound(4096, int(transcript.size() / 2) + 4096, 8192);
}

void LlmClient::complete(const LlmRequest &request, std::function<void(const LlmResult &)> done)
{
    // A new request replaces the previous one without calling its callback:
    // whoever asked again no longer waits for that answer (the "Test" page saw
    // the first "cancelled" wipe the state of the second — 0.2 review).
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
    // The key never goes in plain text to another computer: an "http://" typed
    // by mistake in the address would send the key in the clear over the
    // network (0.2 review).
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
    // Redirects only within the same host: the header with the key does not
    // follow to another server.
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    if (anthropic) {
        // Only what the current API accepts; no temperature/top_p/top_k/thinking
        // (400 on this version) and no prefill. Reasoning stays at low effort.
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
        // No key, no header (Jan refuses an empty Bearer).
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
    post(req, body, anthropic, request.timeoutMs);
}

void LlmClient::post(const QNetworkRequest &req, const QJsonObject &body, bool anthropic, int budgetMs)
{
    QNetworkAccessManager *nam = isLoopback(req.url()) ? d->direct : d->nam;
    QNetworkReply *reply = nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    d->reply = reply;
    d->connect->start(d->connectTimeoutMs);
    // The deadline is for the whole dictation: a retry only gets what is left of it.
    d->total->start(qMax(1000, budgetMs - int(d->clock.elapsed())));
    // The connect timeout holds until the request has been fully sent. Holding
    // it until the response headers would be wrong: a model that thinks before
    // answering (qwen3 on Ollama) only sends headers at the end, and it blew
    // through the 10 s (measured).
    QObject::connect(reply, &QNetworkReply::requestSent, this, [this] { d->connect->stop(); });
    QObject::connect(reply, &QNetworkReply::metaDataChanged, this, [this] { d->connect->stop(); });
    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, anthropic, req, body, budgetMs] {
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
        // An aborted response (timeout) has nothing to read.
        const QByteArray data = d->abortCode.isEmpty() ? reply->readAll() : QByteArray();
        auto finish = [this](LlmResult res) {
            auto cb = std::move(d->done);
            d->done = nullptr;
            if (!res.ok) {
                qCWarning(SURR_NET) << "post-processing failed:" << res.code << res.detail;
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
        // Only once: the retry's body no longer has the field.
        if (refusedReasoningField(status, data, body)) {
            qCInfo(SURR_NET) << "the server refused reasoning_effort (HTTP 400); the request is sent again without it";
            QJsonObject plain = body;
            plain.remove(QStringLiteral("reasoning_effort"));
            post(req, plain, anthropic, budgetMs);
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
            // Only the text blocks: the thinking ones are left out.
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
                // Mistral and others: a list of blocks; only the text ones count.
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
            // `reasoning_content` (Moonshot, DeepSeek) is ignored on purpose.
        }
        text = stripReasoning(text);
        // A small model sometimes returns the transcript still wrapped in the
        // request's markers: they never go into the pasted text.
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
            // Copy before releasing the loop: `*fetch = nullptr` destroys this
            // very function, along with what it captured (0.2 review).
            const auto finish = done;
            const auto found = models;
            *fetch = nullptr;
            finish(*found, i18n("address without https: the key is not sent"));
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
                *fetch = nullptr; // breaks the circular reference of the page loop
                done(*models, status ? QStringLiteral("HTTP %1").arg(status) : reply->errorString());
                return;
            }
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            // OpenAI and almost all: {"data":[{"id":…}]}; Together: a bare list.
            const QJsonArray list = doc.isArray() ? doc.array() : doc.object().value(QStringLiteral("data")).toArray();
            for (const auto &v : list) {
                const QString id = v.toObject().value(QStringLiteral("id")).toString();
                if (!id.isEmpty()) {
                    models->append(id);
                }
            }
            // Pagination with a cap: a server that always says "there is more" (or
            // repeats the same last_id) does not trap surr in an endless loop.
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
