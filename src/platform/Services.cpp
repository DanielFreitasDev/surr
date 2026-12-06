#include "Services.h"

#include "CloudProvider.h"
#include "CustomWords.h"
#include "EnginePaths.h"
#include "GroqProvider.h"
#include "LocalProvider.h"
#include "ModelCatalog.h"
#include "ModelStore.h"
#include "PromptLibrary.h"
#include "SecretStore.h"
#include "Settings.h"
#include "TextPipeline.h"
#include "TranscriptionProfiles.h"

#include <KLocalizedString>

#include <QFileInfo>
#include <QRegularExpression>

namespace surr::Services {

Vocabulary vocabulary(const Settings &settings)
{
    // The text is what Groq (in `prompt`) and the own server (in `hotwords`)
    // always received: the Vocabulary as typed and the custom words,
    // separated by commas.
    const QStringList custom = CustomWords(settings.customWords()).terms();
    QStringList parts{settings.hotwords().trimmed()};
    if (!custom.isEmpty()) {
        parts << custom.join(QStringLiteral(", "));
    }
    parts.removeAll(QString());
    Vocabulary v;
    v.text = parts.join(QStringLiteral(", "));
    // The terms, one by one, for whoever receives a list (keyterm, keywords[]…).
    static const QRegularExpression separators(QStringLiteral("[,\\n]"));
    for (const QString &t : settings.hotwords().split(separators, Qt::SkipEmptyParts) + custom) {
        const QString term = t.trimmed();
        if (!term.isEmpty() && !v.terms.contains(term, Qt::CaseInsensitive)) {
            v.terms << term;
        }
    }
    return v;
}

ProviderKey transcriptionKey(const QString &provider, const Settings &settings, const SecretStore &secrets)
{
    if (provider == QLatin1String(GroqProvider::kId) && SecretStore::groqKeyComesFromEnvironment()) {
        return {secrets.groqApiKey(), KeySource::Environment};
    }
    if (const QString own = secrets.read(SecretStore::transcriptionKeyName(provider)); !own.isEmpty()) {
        return {own, KeySource::Own};
    }
    const TranscriptionProfile *p = TranscriptionProfiles::find(provider);
    if (p && !p->custom && !p->sharesKeyWith.isEmpty()
        && settings.postProcessBaseUrl(p->sharesKeyWith).trimmed().isEmpty()) {
        if (const QString borrowed = secrets.read(SecretStore::llmKeyName(p->sharesKeyWith)); !borrowed.isEmpty()) {
            return {borrowed, KeySource::Borrowed};
        }
    }
    return {};
}

QString transcriptionKeyForLlm(const QString &llmProvider, const Settings &settings, const SecretStore &secrets)
{
    // With another address in the profile, the Transcription key does not go
    // to a host the user did not choose for it.
    if (llmProvider.isEmpty() || !settings.postProcessBaseUrl(llmProvider).trimmed().isEmpty()) {
        return {};
    }
    for (const TranscriptionProfile &p : TranscriptionProfiles::all()) {
        if (p.custom || p.sharesKeyWith != llmProvider) {
            continue;
        }
        const QString key = p.id == QLatin1String(GroqProvider::kId)
            ? secrets.groqApiKey()
            : secrets.read(SecretStore::transcriptionKeyName(p.id));
        if (!key.isEmpty()) {
            return key;
        }
    }
    return {};
}

QString cloudProviderId(const Settings &settings)
{
    const QString id = settings.cloudProvider();
    return TranscriptionProfiles::find(id) ? id : QString::fromLatin1(GroqProvider::kId);
}

void configureCloud(CloudProvider *provider, const QString &providerId, const QString &model,
                    const Settings &settings, const SecretStore &secrets)
{
    provider->setProfile(TranscriptionProfiles::get(providerId));
    provider->setBaseUrl(settings.transcriptionBaseUrl(providerId));
    provider->setApiKey(transcriptionKey(providerId, settings, secrets).key);
    provider->setModel(model.isEmpty() ? settings.transcriptionModel(providerId) : model);
    const Vocabulary v = vocabulary(settings);
    provider->setVocabulary(v.text, v.terms);
}

ITranscriptionProvider *makeTranscriber(const QString &providerId, const QString &model, Settings &settings,
                                        SecretStore &secrets, QNetworkAccessManager *nam, QObject *parent,
                                        bool *wholeFile, QString *problem)
{
    const QString id = providerId.isEmpty() ? settings.provider() : providerId;
    if (wholeFile) {
        *wholeFile = false;
    }
    if (id == QLatin1String(LocalProvider::kId)) {
        auto *p = new LocalProvider(parent);
        ModelStore store(ModelCatalog::builtin(), ModelStore::defaultDirectory());
        store.refresh();
        const QString localModel = model.isEmpty() ? settings.localModel() : model;
        const QString path = store.filePath(localModel);
        // A corrupted file (different SHA) is never used.
        const bool usable = QFileInfo::exists(path) && store.state(localModel) != ModelStore::State::Corrupt;
        p->setEnginePath(EnginePaths::engine());
        p->setModel(localModel, usable ? path : QString());
        p->setAccelerator(settings.localAccelerator());
        p->setGpuDevice(settings.localGpuDevice());
        p->setThreads(settings.localThreads());
        p->setUnloadMinutes(0); // single-task process
        if (wholeFile) {
            *wholeFile = true;
        }
        if (!p->isConfigured()) {
            if (problem) {
                *problem = i18n("The model has not been downloaded yet. Open Settings → Local models.");
            }
            delete p;
            return nullptr;
        }
        return p;
    }

    // Unknown id (a hand-edited surrrc, or from a future version) falls to
    // Groq, as it always did.
    const QString cloudId = TranscriptionProfiles::find(id) ? id : QString::fromLatin1(GroqProvider::kId);
    auto *p = new CloudProvider(TranscriptionProfiles::get(cloudId), nam, parent);
    configureCloud(p, cloudId, model, settings, secrets);
    p->setTimeoutMs(5 * 60'000);
    if (!p->isConfigured()) {
        if (problem) {
            *problem = p->configurationProblem();
        }
        delete p;
        return nullptr;
    }
    return p;
}

PostProcessConfig postProcessConfig(Settings &settings, SecretStore &secrets)
{
    PostProcessConfig c;
    c.providerId = settings.postProcessProvider();
    c.baseUrl = settings.postProcessBaseUrl(c.providerId);
    c.model = settings.postProcessModel(c.providerId);
    // The key is read on the spot: no copy left to go stale when the window
    // changes the key.
    secrets.refresh();
    c.apiKey = secrets.read(SecretStore::llmKeyName(c.providerId));
    // Without its own key, the Transcription one for the same provider applies
    // (Groq since 0.2; the other cloud ones since 0.8), only at the official
    // address.
    if (c.apiKey.isEmpty()) {
        c.apiKey = transcriptionKeyForLlm(c.providerId, settings, secrets);
    }
    const QString promptId = settings.postProcessPrompt();
    c.promptName = promptId;
    c.promptText = settings.userPromptText(promptId);
    if (c.promptText.trimmed().isEmpty()) {
        const PromptEntry *b = PromptLibrary::builtin(promptId);
        c.promptText = (b ? b : PromptLibrary::builtin(QStringLiteral("clean")))->text;
    }
    c.terms = TextPipeline::fixedTerms(settings.hotwords(), settings.customWords());
    c.replacements = settings.replacements();
    c.timeoutSeconds = settings.postProcessTimeoutSeconds();
    c.minLengthRatio = settings.postProcessMinLengthRatio();
    c.maxLengthRatio = settings.postProcessMaxLengthRatio();
    return c;
}

} // namespace surr::Services
