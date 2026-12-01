#include "Services.h"

#include "CepifyProvider.h"
#include "EnginePaths.h"
#include "GroqProvider.h"
#include "LocalProvider.h"
#include "ModelCatalog.h"
#include "ModelStore.h"
#include "PromptLibrary.h"
#include "SecretStore.h"
#include "Settings.h"
#include "TextPipeline.h"

#include <QFileInfo>

namespace surr::Services {

ITranscriptionProvider *makeTranscriber(const QString &providerId, const QString &localModel, Settings &settings,
                                        SecretStore &secrets, QNetworkAccessManager *nam, QObject *parent,
                                        bool *wholeFile, QString *problem)
{
    const QString id = providerId.isEmpty() ? settings.provider() : providerId;
    if (wholeFile) {
        *wholeFile = false;
    }
    ITranscriptionProvider *provider = nullptr;
    if (id == QLatin1String(LocalProvider::kId)) {
        auto *p = new LocalProvider(parent);
        ModelStore store(ModelCatalog::builtin(), ModelStore::defaultDirectory());
        store.refresh();
        const QString model = localModel.isEmpty() ? settings.localModel() : localModel;
        const QString path = store.filePath(model);
        // Arquivo corrompido (SHA diferente) nunca é usado.
        const bool usable = QFileInfo::exists(path) && store.state(model) != ModelStore::State::Corrupt;
        p->setEnginePath(EnginePaths::engine());
        p->setModel(model, usable ? path : QString());
        p->setAccelerator(settings.localAccelerator());
        p->setGpuDevice(settings.localGpuDevice());
        p->setThreads(settings.localThreads());
        p->setUnloadMinutes(0); // processo de uma tarefa só
        provider = p;
        if (wholeFile) {
            *wholeFile = true;
        }
    } else if (id == QLatin1String(CepifyProvider::kId)) {
        auto *p = new CepifyProvider(nam, parent);
        p->setBaseUrl(settings.cepifyBaseUrl());
        p->setApiKey(secrets.read(QLatin1String(SecretStore::kCepifyKey)));
        p->setTimeoutMs(5 * 60'000);
        provider = p;
    } else {
        auto *p = new GroqProvider(nam, parent);
        p->setApiKey(secrets.groqApiKey());
        p->setTimeoutMs(5 * 60'000);
        provider = p;
    }
    if (!provider->isConfigured()) {
        if (problem) {
            *problem = id == QLatin1String("local")
                ? QStringLiteral("O modelo ainda não foi baixado. Abra Configurações → Modelos locais.")
                : QStringLiteral("O serviço escolhido não está configurado (endereço ou chave).");
        }
        delete provider;
        return nullptr;
    }
    return provider;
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
    // A Groq do pós-processamento aceita a mesma chave da transcrição: sem
    // chave própria, vale a que o usuário já salvou (como a sonda faz).
    // Só no endereço padrão da Groq: com outro endereço no perfil, a chave da
    // transcrição não vai para um host que o usuário não escolheu para ela.
    if (c.apiKey.isEmpty() && c.providerId == QLatin1String("groq") && c.baseUrl.trimmed().isEmpty()) {
        c.apiKey = secrets.groqApiKey();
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
