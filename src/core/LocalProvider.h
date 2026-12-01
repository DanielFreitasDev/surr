#pragma once

#include "ITranscriptionProvider.h"

#include <QStringList>

#include <functional>

namespace surr {

class EngineClient;

/**
 * Serviço "Local (neste computador)": transcreve com o `surr-engine`.
 *
 * Regras que vêm do plano 0.2 (D2, D4, F4.5, F4.6):
 *
 *  - **Pré-carga:** `preload()` é chamado ao apertar a tecla, e o modelo
 *    carrega enquanto o usuário fala. Quando a tecla é solta o modelo já está
 *    pronto (o carregamento do Turbo leva ~0,7 s; a fala, segundos).
 *  - **Recuo para a CPU:** se o motor morrer com a GPU no meio de uma
 *    transcrição (driver), o mesmo áudio é refeito na CPU e o resultado sai com
 *    aviso. O próximo carregamento tenta a GPU de novo.
 *  - **Descarregamento ocioso:** depois de `unloadMinutes` sem uso, o motor é
 *    encerrado (único jeito garantido de devolver a VRAM). 0 = logo depois de
 *    transcrever; −1 = nunca. Nunca durante gravação ou transcrição.
 *  - **Prazos:** carregar 180 s; transcrever max(60 s, 10 × duração) na GPU e
 *    max(300 s, 20 × duração) na CPU.
 *  - Mensagens em português, escolhidas pelo código de erro do motor; o texto
 *    técnico vai só para o log, e nunca o texto ditado.
 */
class LocalProvider : public ITranscriptionProvider
{
    Q_OBJECT
public:
    static constexpr const char *kId = "local";

    explicit LocalProvider(QObject *parent = nullptr);
    ~LocalProvider() override;

    QString id() const override;
    QString displayName() const override;
    bool isConfigured() const override;
    qint64 maxUploadBytes() const override;
    bool isBusy() const override;
    void transcribe(const QString &wavPath, const Options &options) override;
    void cancel() override;

    void setEnginePath(const QString &path);
    void setModel(const QString &id, const QString &path);
    QString modelId() const;
    /// `auto`, `gpu` ou `cpu`.
    void setAccelerator(const QString &accelerator);
    void setGpuDevice(const QString &uuid);
    void setThreads(int threads);
    void setUnloadMinutes(int minutes);
    /// Palavras que vão ao modelo quando ele aceita vocabulário.
    void setVocabulary(const QStringList &terms);

    /// Começa a carregar o modelo, se ainda não estiver carregado.
    void preload();
    /// Encerra o motor agora (devolve a VRAM).
    void unload();
    bool isLoaded() const;
    /// O ciclo de ditado começou ou terminou: segura o descarregamento ocioso.
    void setCycleActive(bool active);

    /// Prazo de transcrição para @p audioMs de áudio (público para os testes).
    static int transcribeTimeoutMs(qint64 audioMs, bool onGpu);

Q_SIGNALS:
    /// O modelo carregou (`true`) ou foi descarregado (`false`). @p backend é o
    /// que a transcribe.cpp informou (ex.: "Vulkan1", "CPU").
    void loadedChanged(bool loaded, const QString &backend);

private:
    void startTranscription();
    void ensureLoaded(std::function<void(bool ok, const QString &code)> then);
    void finishFailure(const QString &code, const QString &technical);
    void armIdleTimer();
    QStringList engineArguments(bool forceCpu) const;

    struct Private;
    Private *d;
};

} // namespace surr
