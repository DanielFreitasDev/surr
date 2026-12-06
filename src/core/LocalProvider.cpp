#include "LocalProvider.h"

#include "EngineClient.h"
#include "SurrDebug.h"

#include <KLocalizedString>

#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <limits>

namespace surr {

namespace {
constexpr int kLoadTimeoutMs = 180'000;
constexpr qint64 kWavHeaderBytes = 44;
constexpr qint64 kBytesPerMs = 32; // 16 kHz × 16 bits × mono

qint64 wavDurationMs(const QString &path)
{
    const qint64 size = QFileInfo(path).size();
    return size > kWavHeaderBytes ? (size - kWavHeaderBytes) / kBytesPerMs : 0;
}

/// A sentence for the user from the engine's code (F.12 of the plan): says
/// what happened and what to do, with no code or class name.
TranscriptionFailure failureFor(const QString &code, const QString &technical)
{
    TranscriptionFailure f;
    f.detail = code + QStringLiteral(": ") + technical;
    if (code == QLatin1String("model_not_found") || code == QLatin1String("not_configured")) {
        f.kind = TranscriptionError::NotConfigured;
        f.message = i18n("The model has not been downloaded yet. Open Settings → Local models.");
    } else if (code == QLatin1String("model_invalid")) {
        f.kind = TranscriptionError::NotConfigured;
        f.message = i18n("The model file is invalid. Delete it and download it again in Settings → Local models.");
    } else if (code == QLatin1String("out_of_memory")) {
        f.kind = TranscriptionError::ServerError;
        f.message = i18n("Not enough memory for the local model. Choose a smaller model or use the CPU.");
    } else if (code == QLatin1String("backend")) {
        f.kind = TranscriptionError::ServerError;
        f.message = i18n("The graphics card could not run the model. Try again or choose the CPU.");
    } else if (code == QLatin1String("timeout")) {
        f.kind = TranscriptionError::Timeout;
        f.message = i18n("The local model took too long. Try again or use a lighter model.");
    } else if (code == QLatin1String("cancelled")) {
        f.kind = TranscriptionError::Cancelled;
        f.message = i18n("Transcription cancelled.");
    } else if (code == QLatin1String("not_started")) {
        f.kind = TranscriptionError::NotConfigured;
        f.message = i18n("The local engine was not found. Reinstall surr.");
    } else if (code == QLatin1String("audio_invalid")) {
        f.kind = TranscriptionError::BadRequest;
        f.message = i18n("The recorded audio could not be read.");
    } else if (code == QLatin1String("unsupported_language")) {
        f.kind = TranscriptionError::BadRequest;
        f.message = i18n("This model does not transcribe the chosen language. Change the language or the model.");
    } else {
        f.kind = TranscriptionError::ServerError;
        f.message = i18n("The local engine stopped responding. Try again.");
    }
    return f;
}
} // namespace

struct LocalProvider::Private {
    EngineClient *engine = nullptr;
    QString enginePath;
    QString modelId;
    QString modelPath;
    QString accelerator = QStringLiteral("auto");
    QString gpuDevice;
    int threads = 0;
    int unloadMinutes = 5;
    QStringList vocabulary;

    // State of the model in the engine.
    bool loaded = false;
    bool loading = false;
    QString loadedKey;  ///< path+accelerator of what is loaded
    QString backend;
    bool forceCpu = false; ///< fallback in progress: the next load is on the CPU
    QList<std::function<void(bool, const QString &)>> waitingLoad;

    // Transcription in progress.
    bool busy = false;
    bool cycleActive = false;
    bool retriedOnCpu = false;
    QString wavPath;
    Options options;
    QElapsedTimer clock;
    QString notice;
    /// Notice from the load (GPU unavailable), kept apart: the preload happens
    /// before transcribe(), which clears the dictation's notice.
    QString loadNotice;

    QTimer *idle = nullptr;
};

LocalProvider::LocalProvider(QObject *parent) : ITranscriptionProvider(parent), d(new Private)
{
    d->engine = new EngineClient(this);
    d->idle = new QTimer(this);
    d->idle->setSingleShot(true);
    connect(d->idle, &QTimer::timeout, this, [this] {
        if (!d->busy && !d->cycleActive && !d->loading) {
            qCInfo(SURR_ENGINE) << "local model idle; unloading";
            unload();
        }
    });
    connect(d->engine, &EngineClient::finished, this, [this] {
        const bool was = d->loaded;
        d->loaded = false;
        d->loadedKey.clear();
        if (was) {
            Q_EMIT loadedChanged(false, QString());
        }
    });
}

LocalProvider::~LocalProvider() { delete d; }

QString LocalProvider::id() const { return QString::fromLatin1(kId); }
QString LocalProvider::displayName() const { return i18n("Local (this computer)"); }

bool LocalProvider::isConfigured() const
{
    return !d->modelPath.isEmpty() && QFileInfo::exists(d->modelPath) && !d->enginePath.isEmpty();
}

qint64 LocalProvider::maxUploadBytes() const
{
    // There is no upload: the limit is the engine's memory, and the file goes
    // by path. An hour of 16 kHz mono audio takes 115 MB.
    return 4LL * 1024 * 1024 * 1024;
}

bool LocalProvider::isBusy() const { return d->busy; }

void LocalProvider::setEnginePath(const QString &path)
{
    d->enginePath = path;
    d->engine->setProgram(path);
}

void LocalProvider::setModel(const QString &id, const QString &path)
{
    d->modelId = id;
    d->modelPath = path;
}

QString LocalProvider::modelId() const { return d->modelId; }
void LocalProvider::setAccelerator(const QString &a) { d->accelerator = a.isEmpty() ? QStringLiteral("auto") : a; }
void LocalProvider::setGpuDevice(const QString &uuid) { d->gpuDevice = uuid; }
void LocalProvider::setThreads(int threads) { d->threads = qMax(0, threads); }
void LocalProvider::setUnloadMinutes(int minutes) { d->unloadMinutes = minutes; }
void LocalProvider::setVocabulary(const QStringList &terms) { d->vocabulary = terms; }
bool LocalProvider::isLoaded() const { return d->loaded; }

void LocalProvider::setCycleActive(bool active)
{
    d->cycleActive = active;
    if (active) {
        d->idle->stop();
    } else if (!d->busy) {
        armIdleTimer();
    }
}

int LocalProvider::transcribeTimeoutMs(qint64 audioMs, bool onGpu)
{
    const qint64 ms = onGpu ? qMax<qint64>(60'000, 10 * audioMs) : qMax<qint64>(300'000, 20 * audioMs);
    return int(qMin<qint64>(ms, std::numeric_limits<int>::max()));
}

QStringList LocalProvider::engineArguments(bool forceCpu) const
{
    const QString accel = forceCpu ? QStringLiteral("cpu") : d->accelerator;
    return {QStringLiteral("--accelerator"), accel};
}

void LocalProvider::preload()
{
    if (!isConfigured()) {
        return;
    }
    d->idle->stop();
    ensureLoaded([](bool, const QString &) {});
}

void LocalProvider::ensureLoaded(std::function<void(bool ok, const QString &code)> then)
{
    const bool cpu = d->forceCpu || d->accelerator == QLatin1String("cpu");
    const QString key = d->modelPath + QLatin1Char('|') + (cpu ? QStringLiteral("cpu") : d->accelerator)
        + QLatin1Char('|') + d->gpuDevice + QLatin1Char('|') + QString::number(d->threads);
    if (d->loaded && d->loadedKey == key && d->engine->isRunning()) {
        then(true, QString());
        return;
    }
    d->waitingLoad.append(std::move(then));
    if (d->loading) {
        return;
    }
    d->loading = true;
    // Different arguments (another accelerator) make the client start a new
    // engine: the backend mask is fixed when the process starts.
    d->engine->setArguments(engineArguments(cpu));
    const QJsonObject req{{QStringLiteral("op"), QStringLiteral("load")},
                          {QStringLiteral("model"), d->modelPath},
                          {QStringLiteral("accelerator"), cpu ? QStringLiteral("cpu") : d->accelerator},
                          {QStringLiteral("device"), d->gpuDevice},
                          {QStringLiteral("threads"), d->threads}};
    QPointer<LocalProvider> self(this);
    d->engine->request(req, kLoadTimeoutMs, [self, key](const EngineReply &r) {
        if (!self) {
            return;
        }
        auto *d = self->d;
        d->loading = false;
        if (r.ok) {
            d->loaded = true;
            d->loadedKey = key;
            d->backend = r.data.value(QStringLiteral("backend")).toString();
            const QString fallback = r.data.value(QStringLiteral("fallback")).toString();
            if (!fallback.isEmpty()) {
                qCWarning(SURR_ENGINE) << "loaded on the CPU instead of the GPU:" << fallback;
                d->loadNotice = i18n("The GPU was not available; the model ran on the CPU.");
            }
            qCInfo(SURR_ENGINE) << "model" << d->modelId << "loaded in"
                                << r.data.value(QStringLiteral("loadMs")).toInteger() << "ms on backend"
                                << d->backend;
            Q_EMIT self->loadedChanged(true, d->backend);
        } else {
            // The engine unloads the previous model before loading another: after
            // a failure, nothing is loaded (0.2 review finding).
            const bool was = d->loaded;
            d->loaded = false;
            d->loadedKey.clear();
            if (was) {
                Q_EMIT self->loadedChanged(false, QString());
            }
            qCWarning(SURR_ENGINE) << "failed to load the local model:" << r.code << r.message;
        }
        const auto waiting = std::move(d->waitingLoad);
        d->waitingLoad.clear();
        for (const auto &fn : waiting) {
            fn(r.ok, r.code);
        }
    });
}

void LocalProvider::transcribe(const QString &wavPath, const Options &options)
{
    if (d->busy) {
        TranscriptionFailure f;
        f.kind = TranscriptionError::BadRequest;
        f.message = i18n("A transcription is already in progress.");
        Q_EMIT failed(f);
        return;
    }
    if (!isConfigured()) {
        Q_EMIT failed(failureFor(QStringLiteral("not_configured"), QStringLiteral("model missing")));
        return;
    }
    d->idle->stop();
    d->busy = true;
    d->retriedOnCpu = false;
    d->notice.clear();
    d->wavPath = wavPath;
    d->options = options;
    d->clock.start();
    startTranscription();
}

void LocalProvider::startTranscription()
{
    QPointer<LocalProvider> self(this);
    ensureLoaded([self](bool ok, const QString &code) {
        if (!self || !self->d->busy) {
            return;
        }
        if (!ok) {
            self->finishFailure(code, QStringLiteral("load"));
            return;
        }
        auto *d = self->d;
        const bool onGpu = !d->backend.startsWith(QLatin1String("CPU"), Qt::CaseInsensitive)
            && !d->backend.isEmpty();
        QJsonArray vocab;
        for (const QString &t : std::as_const(d->vocabulary)) {
            vocab.append(t);
        }
        const QJsonObject req{{QStringLiteral("op"), QStringLiteral("transcribe")},
                              {QStringLiteral("wav"), d->wavPath},
                              {QStringLiteral("language"), d->options.language},
                              {QStringLiteral("prompt"), d->options.prompt},
                              {QStringLiteral("vocabulary"), vocab}};
        const int timeout = transcribeTimeoutMs(wavDurationMs(d->wavPath), onGpu);
        d->engine->request(req, timeout, [self, onGpu](const EngineReply &r) {
            if (!self || !self->d->busy) {
                return;
            }
            auto *d = self->d;
            if (r.ok) {
                TranscriptionResult result;
                result.text = r.data.value(QStringLiteral("text")).toString().trimmed();
                result.provider = self->id();
                result.model = d->modelId;
                result.latency = std::chrono::milliseconds(d->clock.elapsed());
                result.audioBytes = QFileInfo(d->wavPath).size();
                for (const auto &v : r.data.value(QStringLiteral("segments")).toArray()) {
                    const QJsonObject s = v.toObject();
                    result.segments.append({s.value(QStringLiteral("t0")).toInteger(),
                                            s.value(QStringLiteral("t1")).toInteger(),
                                            s.value(QStringLiteral("text")).toString()});
                }
                if (!r.data.value(QStringLiteral("fallback")).toString().isEmpty()) {
                    d->notice = i18n("The GPU failed; this dictation was transcribed on the CPU.");
                    // The engine reloaded the model on the CPU on its own: the
                    // next dictation sends a load again, which tries the GPU
                    // (without this it stayed on the CPU until the idle unloading).
                    d->loaded = false;
                    d->loadedKey.clear();
                    Q_EMIT self->loadedChanged(false, QString());
                }
                result.notice = !d->notice.isEmpty() ? d->notice : d->loadNotice;
                d->loadNotice.clear();
                d->busy = false;
                d->forceCpu = false; // the GPU is tried again on the next load
                qCInfo(SURR_ENGINE) << "local transcription in" << result.latency.count() << "ms;"
                                    << result.text.size() << "characters";
                self->armIdleTimer();
                if (result.text.isEmpty()) {
                    TranscriptionFailure f;
                    f.kind = TranscriptionError::EmptyResult;
                    f.message = i18n("Nothing was recognized in the audio.");
                    Q_EMIT self->failed(f);
                    return;
                }
                Q_EMIT self->finished(result);
                return;
            }
            // The engine died or hung on the GPU: redo this audio on the CPU,
            // once. The video driver, not the audio, is the most common suspect.
            if (onGpu && !d->retriedOnCpu
                && (r.code == QLatin1String("crashed") || r.code == QLatin1String("backend"))) {
                qCWarning(SURR_ENGINE) << "the engine failed on the GPU (" << r.code << "); redoing on the CPU";
                d->retriedOnCpu = true;
                d->forceCpu = true;
                d->loaded = false;
                d->notice = i18n("The GPU failed; this dictation was transcribed on the CPU.");
                self->startTranscription();
                return;
            }
            self->finishFailure(r.code, r.message);
        });
    });
}

void LocalProvider::finishFailure(const QString &code, const QString &technical)
{
    d->busy = false;
    d->forceCpu = false;
    qCWarning(SURR_ENGINE) << "local transcription failed:" << code << technical;
    armIdleTimer();
    Q_EMIT failed(failureFor(code, technical));
}

void LocalProvider::cancel()
{
    if (!d->busy) {
        return;
    }
    d->engine->cancel();
    d->busy = false;
    d->forceCpu = false;
    // Answer right away: the engine confirms the cancellation afterwards, but
    // whoever cancelled does not need to wait for that.
    TranscriptionFailure f = failureFor(QStringLiteral("cancelled"), QString());
    armIdleTimer();
    Q_EMIT failed(f);
}

void LocalProvider::unload()
{
    d->idle->stop();
    d->engine->stop();
}

void LocalProvider::armIdleTimer()
{
    if (d->cycleActive || d->busy) {
        return;
    }
    if (d->unloadMinutes < 0) {
        d->idle->stop();
        return;
    }
    // 0 = unload right after transcribing; the minimal delay lets the end
    // signal arrive before the process exits.
    d->idle->start(d->unloadMinutes == 0 ? 100 : d->unloadMinutes * 60'000);
}

} // namespace surr
