#pragma once

#include <QJsonObject>

#include <atomic>
#include <string>

struct transcribe_model;
struct transcribe_session;
struct transcribe_vad_session;

namespace surr::engine {

/**
 * O motor em si: VAD, carregar, transcrever, descarregar.
 *
 * Roda numa thread só (a do worker em `main.cpp`). O único estado tocado por
 * outra thread é `abortFlag`, que a thread de leitura liga quando chega um
 * `cancel` — é o que a `transcribe.cpp` consulta pelo callback de abortar.
 *
 * Toda resposta é um objeto JSON com `ok` e, em erro, `error.code` estável. A
 * frase para o usuário é escolhida no daemon, pelo código: aqui só há texto
 * técnico, e nunca o texto transcrito no log.
 */
class Engine
{
public:
    /// @p allowGpu falso fixa a máscara em CPU: o Vulkan nem é registrado.
    Engine(bool allowGpu, std::string vadModelPath);
    ~Engine();

    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    QJsonObject hello();
    QJsonObject vad(const QJsonObject &request);
    QJsonObject load(const QJsonObject &request);
    QJsonObject transcribe(const QJsonObject &request);
    QJsonObject unload();

    /// Lista de dispositivos, como `hello` devolve.
    QJsonArray devices();

    std::atomic<bool> abortFlag{false};

private:
    bool ensureBackends(QString &error);
    bool ensureVad(QString &error);
    QJsonObject doLoad(const QString &path, const QString &accelerator, const QString &deviceUuid,
                       int threads, bool forceCpu);

    bool m_allowGpu;
    std::string m_vadPath;
    bool m_backendsReady = false;

    transcribe_model *m_vadModel = nullptr;
    transcribe_vad_session *m_vadSession = nullptr;

    transcribe_model *m_model = nullptr;
    transcribe_session *m_session = nullptr;
    QString m_modelPath;
    QString m_modelAccelerator;
    QString m_modelDevice;
    QString m_backend;
    QString m_deviceDescription;
    int m_threads = 0;
    /// O modelo atual é um recuo para a CPU depois de falha na GPU. O próximo
    /// `load` com `auto`/`gpu` tenta a GPU de novo — o Handy, depois de uma
    /// falha, desiste da GPU até o fim da sessão.
    bool m_onFallback = false;
};

/// Núcleos físicos (sem contar SMT), lidos da topologia do kernel.
int physicalCores();

} // namespace surr::engine
