#include "PostProcessor.h"

#include "PromptLibrary.h"
#include "SurrDebug.h"

#include <KLocalizedString>

namespace surr {

PostProcessor::PostProcessor(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), m_client(new LlmClient(nam, this))
{
}

QString PostProcessor::noticeFor(const QString &failure, NoticeContext context)
{
    // Two full sentences per failure, never a fragment swapped inside a
    // translated sentence: each language words them its own way.
    const bool dictation = context == NoticeContext::Dictation;
    if (failure == QLatin1String("not_configured")) {
        return dictation ? i18n("Post-processing has no provider or key: pasted without refining.")
                         : i18n("Post-processing has no provider or key: the text was left as it was.");
    }
    if (failure == QLatin1String("auth")) {
        return dictation ? i18n("The provider rejected the key: pasted without refining.")
                         : i18n("The provider rejected the key: the text was left as it was.");
    }
    if (failure == QLatin1String("insecure")) {
        return dictation ? i18n("Address without https: the key was not sent. Pasted without refining.")
                         : i18n("Address without https: the key was not sent. The text was left as it was.");
    }
    if (failure == QLatin1String("timeout") || failure == QLatin1String("connect_timeout")) {
        return dictation ? i18n("Refinement took too long: pasted without refining.")
                         : i18n("Refinement took too long: the text was left as it was.");
    }
    return dictation ? i18n("Pasted without refining.") : i18n("The text was left as it was.");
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
            // A response that shrank or grew too much is usually the LLM
            // answering the speech instead of correcting it.
            o.failure = QStringLiteral("absurd_length");
            qCWarning(SURR_NET) << "post-processing discarded: length" << r.text.size() << "for input of"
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
