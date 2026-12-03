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

#include <QFileInfo>
#include <QRegularExpression>

namespace surr::Services {

Vocabulary vocabulary(const Settings &settings)
{
    // O texto é o que a Groq (em `prompt`) e o servidor próprio (em
    // `hotwords`) sempre receberam: o Vocabulário como foi digitado e as
    // palavras personalizadas, separados por vírgula.
    const QStringList custom = CustomWords(settings.customWords()).terms();
    QStringList parts{settings.hotwords().trimmed()};
    if (!custom.isEmpty()) {
        parts << custom.join(QStringLiteral(", "));
    }
    parts.removeAll(QString());
    Vocabulary v;
    v.text = parts.join(QStringLiteral(", "));
    // Os termos, um a um, para quem recebe lista (keyterm, keywords[]…).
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
    // Com outro endereço no perfil, a chave da Transcrição não vai para um
    // host que o usuário não escolheu para ela.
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
        // Arquivo corrompido (SHA diferente) nunca é usado.
        const bool usable = QFileInfo::exists(path) && store.state(localModel) != ModelStore::State::Corrupt;
        p->setEnginePath(EnginePaths::engine());
        p->setModel(localModel, usable ? path : QString());
        p->setAccelerator(settings.localAccelerator());
        p->setGpuDevice(settings.localGpuDevice());
        p->setThreads(settings.localThreads());
        p->setUnloadMinutes(0); // processo de uma tarefa só
        if (wholeFile) {
            *wholeFile = true;
        }
        if (!p->isConfigured()) {
            if (problem) {
                *problem = QStringLiteral("O modelo ainda não foi baixado. Abra Configurações → Modelos locais.");
            }
            delete p;
            return nullptr;
        }
        return p;
    }

    // Id desconhecido (um surrrc editado à mão, ou de uma versão futura) cai
    // na Groq, como sempre caiu.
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
    // A chave é lida na hora: nenhuma cópia para ficar velha quando a janela
    // trocar a chave.
    secrets.refresh();
    c.apiKey = secrets.read(SecretStore::llmKeyName(c.providerId));
    // Sem chave própria, vale a da Transcrição do mesmo provedor (a Groq desde
    // a 0.2; os outros da nuvem desde a 0.8), só no endereço oficial.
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
