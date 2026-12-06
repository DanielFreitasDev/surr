#pragma once

#include <QJsonObject>

#include <atomic>
#include <string>

struct transcribe_model;
struct transcribe_session;
struct transcribe_vad_session;

namespace surr::engine {

/**
 * The engine itself: VAD, load, transcribe, unload.
 *
 * It runs on a single thread (the worker in `main.cpp`). The only state touched
 * by another thread is `abortFlag`, which the reader thread sets when a
 * `cancel` arrives; it is what `transcribe.cpp` polls through the abort
 * callback.
 *
 * Every response is a JSON object with `ok` and, on error, a stable
 * `error.code`. The sentence for the user is chosen in the daemon, from the
 * code: here there is only technical text, and never the transcribed text in
 * the log.
 */
class Engine
{
public:
    /// With @p allowGpu false the mask is pinned to CPU: Vulkan is not even registered.
    Engine(bool allowGpu, std::string vadModelPath);
    ~Engine();

    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    QJsonObject hello();
    QJsonObject vad(const QJsonObject &request);
    QJsonObject load(const QJsonObject &request);
    QJsonObject transcribe(const QJsonObject &request);
    QJsonObject unload();

    /// Device list, as `hello` returns it.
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
    /// The current model is a fallback to the CPU after a GPU failure. The next
    /// `load` with `auto`/`gpu` tries the GPU again; Handy, after a failure,
    /// gives up on the GPU until the end of the session.
    bool m_onFallback = false;
};

/// Physical cores (not counting SMT), read from the kernel topology.
int physicalCores();

} // namespace surr::engine
