#include "VadAnalyzer.h"

#include "EngineClient.h"
#include "SurrDebug.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>

namespace surr {

namespace {
constexpr int kDefaultTimeoutMs = 15'000;
constexpr int kIdleStopMs = 10 * 60'000;
} // namespace

struct VadAnalyzer::Private {
    EngineClient *engine = nullptr;
    QString modelPath;
    int timeoutMs = kDefaultTimeoutMs;
    QTimer *idle = nullptr;
};

VadAnalyzer::VadAnalyzer(QObject *parent) : QObject(parent), d(new Private)
{
    d->engine = new EngineClient(this);
    d->engine->setArguments({QStringLiteral("--accelerator"), QStringLiteral("cpu")});
    d->idle = new QTimer(this);
    d->idle->setSingleShot(true);
    d->idle->setInterval(kIdleStopMs);
    connect(d->idle, &QTimer::timeout, this, [this] {
        if (!d->engine->isBusy()) {
            d->engine->stop();
        }
    });
}

VadAnalyzer::~VadAnalyzer() { delete d; }

void VadAnalyzer::setEnginePath(const QString &path) { d->engine->setProgram(path); }

void VadAnalyzer::setModelPath(const QString &path)
{
    d->modelPath = path;
    QStringList args{QStringLiteral("--accelerator"), QStringLiteral("cpu")};
    if (!path.isEmpty()) {
        args << QStringLiteral("--vad-model") << path;
    }
    d->engine->setArguments(args);
}

void VadAnalyzer::setTimeoutMs(int ms) { d->timeoutMs = ms; }

void VadAnalyzer::analyze(const QString &wavPath, const VadParams &params, const QString &trimTo,
                          std::function<void(const VadResult &)> done)
{
    d->idle->stop();
    QJsonObject req{{QStringLiteral("op"), QStringLiteral("vad")},
                    {QStringLiteral("wav"), wavPath},
                    {QStringLiteral("threshold"), params.threshold},
                    {QStringLiteral("minSpeechMs"), params.minSpeechMs},
                    {QStringLiteral("minSilenceMs"), params.minSilenceMs},
                    {QStringLiteral("paddingMs"), params.paddingMs},
                    {QStringLiteral("maxSpeechMs"), params.maxSpeechMs}};
    if (!trimTo.isEmpty()) {
        req.insert(QStringLiteral("trimTo"), trimTo);
    }
    QPointer<VadAnalyzer> self(this);
    d->engine->request(req, d->timeoutMs, [self, done](const EngineReply &r) {
        VadResult out;
        out.ok = r.ok;
        out.error = r.code;
        if (r.ok) {
            out.speechMs = r.data.value(QStringLiteral("speechMs")).toInteger();
            out.durationMs = r.data.value(QStringLiteral("durationMs")).toInteger();
            for (const auto &v : r.data.value(QStringLiteral("segments")).toArray()) {
                const QJsonArray s = v.toArray();
                out.segments.append({s.at(0).toInteger(), s.at(1).toInteger()});
            }
            out.trimmedPath = r.data.value(QStringLiteral("trimmed")).toObject().value(QStringLiteral("path")).toString();
            qCDebug(SURR_ENGINE) << "VAD:" << out.speechMs << "ms of speech in" << out.durationMs << "ms";
        } else {
            qCWarning(SURR_ENGINE) << "the VAD failed (" << r.code << "); continuing with the whole audio";
        }
        if (self) {
            self->d->idle->start();
        }
        if (done) {
            done(out);
        }
    });
}

void VadAnalyzer::cancel() { d->engine->cancel(); }
void VadAnalyzer::stop() { d->engine->stop(); }

} // namespace surr
