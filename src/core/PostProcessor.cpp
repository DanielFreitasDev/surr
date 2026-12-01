#include "PostProcessor.h"

#include "PromptLibrary.h"
#include "SurrDebug.h"

namespace surr {

PostProcessor::PostProcessor(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), m_client(new LlmClient(nam, this))
{
}

QString PostProcessor::noticeFor(const QString &failure)
{
    if (failure == QLatin1String("not_configured")) {
        return QStringLiteral("Pós-processamento sem provedor ou chave: colado sem refinar.");
    }
    if (failure == QLatin1String("auth")) {
        return QStringLiteral("O provedor recusou a chave: colado sem refinar.");
    }
    if (failure == QLatin1String("insecure")) {
        return QStringLiteral("Endereço sem https: a chave não foi enviada. Colado sem refinar.");
    }
    if (failure == QLatin1String("timeout") || failure == QLatin1String("connect_timeout")) {
        return QStringLiteral("O refinamento demorou demais: colado sem refinar.");
    }
    return QStringLiteral("Colado sem refinar.");
}

void PostProcessor::run(const PostProcessConfig &config, const QString &text,
                        std::function<void(const PostProcessOutcome &)> done)
{
    const LlmProfile *profile = LlmProfiles::find(config.providerId);
    if (!profile) {
        PostProcessOutcome o;
        o.failure = QStringLiteral("not_configured");
        done(o);
        return;
    }
    LlmRequest req;
    req.profile = *profile;
    req.baseUrl = config.baseUrl;
    req.model = config.model.isEmpty() ? profile->defaultModel : config.model;
    req.apiKey = config.apiKey;
    req.systemPrompt = PromptLibrary::systemPrompt(config.promptText, config.terms, config.replacements);
    req.transcript = text;
    req.timeoutMs = qMax(1, config.timeoutSeconds) * 1000;
    const QString model = req.model;
    const double minR = config.minLengthRatio, maxR = config.maxLengthRatio;
    m_client->complete(req, [text, model, minR, maxR, done](const LlmResult &r) {
        PostProcessOutcome o;
        o.latencyMs = r.latencyMs;
        o.model = model;
        if (!r.ok) {
            o.failure = r.code;
        } else if (!PromptLibrary::acceptable(text, r.text, minR, maxR)) {
            // Resposta que encolheu ou inchou demais costuma ser o LLM
            // respondendo à fala em vez de corrigi-la.
            o.failure = QStringLiteral("absurd_length");
            qCWarning(SURR_NET) << "pós-processamento descartado: tamanho" << r.text.size() << "para entrada de"
                                << text.size();
        } else {
            o.ok = true;
            o.text = r.text;
        }
        done(o);
    });
}

void PostProcessor::cancel() { m_client->cancel(); }

} // namespace surr
