#include "LocalProvider.h"

#include "EngineClient.h"
#include "SurrDebug.h"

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

/// Frase para o usuário a partir do código do motor (F.12 do plano): diz o
/// que aconteceu e o que fazer, sem código nem nome de classe.
TranscriptionFailure failureFor(const QString &code, const QString &technical)
{
    TranscriptionFailure f;
    f.detail = code + QStringLiteral(": ") + technical;
    if (code == QLatin1String("model_not_found") || code == QLatin1String("not_configured")) {
        f.kind = TranscriptionError::NotConfigured;
        f.message = QStringLiteral("O modelo ainda não foi baixado. Abra Configurações → Modelos locais.");
    } else if (code == QLatin1String("model_invalid")) {
        f.kind = TranscriptionError::NotConfigured;
        f.message = QStringLiteral("O arquivo do modelo é inválido. Apague e baixe de novo em Configurações → Modelos locais.");
    } else if (code == QLatin1String("out_of_memory")) {
        f.kind = TranscriptionError::ServerError;
        f.message = QStringLiteral("Faltou memória para o modelo local. Escolha um modelo menor ou use a CPU.");
    } else if (code == QLatin1String("backend")) {
        f.kind = TranscriptionError::ServerError;
        f.message = QStringLiteral("A placa de vídeo não conseguiu rodar o modelo. Tente de novo ou escolha a CPU.");
    } else if (code == QLatin1String("timeout")) {
        f.kind = TranscriptionError::Timeout;
        f.message = QStringLiteral("O modelo local demorou demais. Tente de novo ou use um modelo mais leve.");
    } else if (code == QLatin1String("cancelled")) {
        f.kind = TranscriptionError::Cancelled;
        f.message = QStringLiteral("Transcrição cancelada.");
    } else if (code == QLatin1String("not_started")) {
        f.kind = TranscriptionError::NotConfigured;
        f.message = QStringLiteral("O motor local não foi encontrado. Reinstale o surr.");
    } else if (code == QLatin1String("audio_invalid")) {
        f.kind = TranscriptionError::BadRequest;
        f.message = QStringLiteral("O áudio gravado não pôde ser lido.");
    } else if (code == QLatin1String("unsupported_language")) {
        f.kind = TranscriptionError::BadRequest;
        f.message = QStringLiteral("Este modelo não transcreve o idioma escolhido. Troque o idioma ou o modelo.");
    } else {
        f.kind = TranscriptionError::ServerError;
        f.message = QStringLiteral("O motor local parou de responder. Tente de novo.");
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

    // Estado do modelo no motor.
    bool loaded = false;
    bool loading = false;
    QString loadedKey;  ///< caminho+acelerador do que está carregado
    QString backend;
    bool forceCpu = false; ///< recuo em curso: a próxima carga é na CPU
    QList<std::function<void(bool, const QString &)>> waitingLoad;

    // Transcrição em curso.
    bool busy = false;
    bool cycleActive = false;
    bool retriedOnCpu = false;
    QString wavPath;
    Options options;
    QElapsedTimer clock;
    QString notice;
    /// Aviso da carga (GPU indisponível), guardado à parte: a pré-carga
    /// acontece antes do transcribe(), que limpa o aviso do ditado.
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
            qCInfo(SURR_ENGINE) << "modelo local ocioso; descarregando";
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
QString LocalProvider::displayName() const { return QStringLiteral("Local (neste computador)"); }

bool LocalProvider::isConfigured() const
{
    return !d->modelPath.isEmpty() && QFileInfo::exists(d->modelPath) && !d->enginePath.isEmpty();
}

qint64 LocalProvider::maxUploadBytes() const
{
    // Não há envio: o limite é o da memória do motor, e o arquivo vai por
    // caminho. Uma hora de áudio em 16 kHz mono ocupa 115 MB.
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
    // Argumentos diferentes (outro acelerador) fazem o cliente subir um motor
    // novo: a máscara de backends é fixada na partida do processo.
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
                qCWarning(SURR_ENGINE) << "carregado na CPU em vez da GPU:" << fallback;
                d->loadNotice = QStringLiteral("A GPU não estava disponível; o modelo rodou na CPU.");
            }
            qCInfo(SURR_ENGINE) << "modelo" << d->modelId << "carregado em"
                                << r.data.value(QStringLiteral("loadMs")).toInteger() << "ms no backend"
                                << d->backend;
            Q_EMIT self->loadedChanged(true, d->backend);
        } else {
            // O motor descarrega o modelo anterior antes de carregar outro:
            // depois de uma falha, nada está carregado (achado da revisão da 0.2).
            const bool was = d->loaded;
            d->loaded = false;
            d->loadedKey.clear();
            if (was) {
                Q_EMIT self->loadedChanged(false, QString());
            }
            qCWarning(SURR_ENGINE) << "falha ao carregar o modelo local:" << r.code << r.message;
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
        f.message = QStringLiteral("Já há uma transcrição em andamento.");
        Q_EMIT failed(f);
        return;
    }
    if (!isConfigured()) {
        Q_EMIT failed(failureFor(QStringLiteral("not_configured"), QStringLiteral("modelo ausente")));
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
            self->finishFailure(code, QStringLiteral("carregar"));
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
                    d->notice = QStringLiteral("A GPU falhou; este ditado foi transcrito na CPU.");
                    // O motor recarregou o modelo na CPU por conta própria: o
                    // próximo ditado manda um load de novo, que tenta a GPU
                    // (sem isto ele seguia na CPU até o descarregamento ocioso).
                    d->loaded = false;
                    d->loadedKey.clear();
                    Q_EMIT self->loadedChanged(false, QString());
                }
                result.notice = !d->notice.isEmpty() ? d->notice : d->loadNotice;
                d->loadNotice.clear();
                d->busy = false;
                d->forceCpu = false; // a GPU é tentada de novo no próximo carregamento
                qCInfo(SURR_ENGINE) << "transcrição local em" << result.latency.count() << "ms;"
                                    << result.text.size() << "caracteres";
                self->armIdleTimer();
                if (result.text.isEmpty()) {
                    TranscriptionFailure f;
                    f.kind = TranscriptionError::EmptyResult;
                    f.message = QStringLiteral("Nada foi reconhecido no áudio.");
                    Q_EMIT self->failed(f);
                    return;
                }
                Q_EMIT self->finished(result);
                return;
            }
            // O motor morreu ou travou com a GPU: refaz este áudio na CPU,
            // uma vez. É o driver de vídeo, não o áudio, o suspeito mais comum.
            if (onGpu && !d->retriedOnCpu
                && (r.code == QLatin1String("crashed") || r.code == QLatin1String("backend"))) {
                qCWarning(SURR_ENGINE) << "o motor falhou na GPU (" << r.code << "); refazendo na CPU";
                d->retriedOnCpu = true;
                d->forceCpu = true;
                d->loaded = false;
                d->notice = QStringLiteral("A GPU falhou; este ditado foi transcrito na CPU.");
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
    qCWarning(SURR_ENGINE) << "transcrição local falhou:" << code << technical;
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
    // Responde já: o motor confirma o cancelamento em seguida, mas quem
    // cancelou não precisa esperar por isso.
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
    // 0 = descarrega logo depois de transcrever; o atraso mínimo deixa o
    // sinal de fim chegar antes de o processo sair.
    d->idle->start(d->unloadMinutes == 0 ? 100 : d->unloadMinutes * 60'000);
}

} // namespace surr
