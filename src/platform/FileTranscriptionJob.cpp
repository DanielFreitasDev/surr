#include "FileTranscriptionJob.h"

#include "AudioFileDecoder.h"
#include "FileChunks.h"
#include "ITranscriptionProvider.h"
#include "SurrDebug.h"
#include "VadAnalyzer.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <memory>

namespace surr {

struct FileTranscriptionJob::Private {
    ITranscriptionProvider *provider = nullptr;
    VadAnalyzer *vad = nullptr;
    AudioFileDecoder *decoder = nullptr;
    QString language;
    bool wholeFile = false;
    std::unique_ptr<QTemporaryDir> work;
    QString wav;
    qint64 durationMs = 0;
    QList<Chunk> chunks;
    int next = 0;
    QList<QPair<Chunk, TranscriptionResult>> parts;
    QElapsedTimer clock;
    bool running = false;
    std::function<void(const FileTranscription &)> done;
    QMetaObject::Connection finishedConn;
    QMetaObject::Connection failedConn;
};

FileTranscriptionJob::FileTranscriptionJob(ITranscriptionProvider *provider, VadAnalyzer *vad, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->provider = provider;
    d->vad = vad;
    d->decoder = new AudioFileDecoder(this);
    connect(d->decoder, &AudioFileDecoder::progress, this, [this](qint64 got, qint64 total) {
        Q_EMIT progress(QStringLiteral("Convertendo o áudio…"), total > 0 ? 0.2 * double(got) / total : 0.0);
    });
}

FileTranscriptionJob::~FileTranscriptionJob()
{
    disconnect(d->finishedConn);
    disconnect(d->failedConn);
    delete d;
}

void FileTranscriptionJob::setLanguage(const QString &language) { d->language = language; }
void FileTranscriptionJob::setWholeFile(bool whole) { d->wholeFile = whole; }

void FileTranscriptionJob::start(const QString &inputFile, std::function<void(const FileTranscription &)> done)
{
    d->done = std::move(done);
    d->running = true;
    d->parts.clear();
    d->chunks.clear();
    d->next = 0;
    d->clock.start();
    // O WAV de trabalho mora no runtime do usuário (tmpfs, 0700) e some no fim.
    const QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    d->work = std::make_unique<QTemporaryDir>(base + QStringLiteral("/surr-arquivo-XXXXXX"));
    if (!d->work->isValid()) {
        finish({false, QStringLiteral("Não foi possível criar a pasta de trabalho.")});
        return;
    }
    d->wav = d->work->filePath(QStringLiteral("audio.wav"));
    Q_EMIT progress(QStringLiteral("Convertendo o áudio…"), 0.0);
    d->decoder->decode(inputFile, d->wav, [this](bool ok, const QString &err, qint64 ms, const QString &via) {
        if (!d->running) {
            return;
        }
        if (!ok) {
            qCWarning(SURR_AUDIO) << "decodificação falhou:" << err;
            finish({false, QStringLiteral("Não foi possível ler o áudio deste arquivo.")});
            return;
        }
        d->durationMs = ms > 0 ? ms : FileChunks::wavDurationMs(d->wav);
        qCInfo(SURR_AUDIO) << "arquivo convertido por" << via << ":" << d->durationMs << "ms de áudio";
        Q_EMIT progress(QStringLiteral("Procurando a fala…"), 0.2);
        if (d->wholeFile) {
            d->chunks = {{0, d->durationMs}};
            transcribeNext();
            return;
        }
        VadParams p;
        p.maxSpeechMs = 40'000;
        p.paddingMs = 300;
        d->vad->setTimeoutMs(int(qBound(qint64(15'000), d->durationMs / 5, qint64(30 * 60'000))));
        d->vad->analyze(d->wav, p, QString(), [this](const VadResult &r) {
            if (!d->running) {
                return;
            }
            if (r.ok) {
                // Folga de 300 ms nas pontas de cada trecho, como no ditado.
                QList<QPair<qint64, qint64>> padded;
                for (const auto &[s, e] : r.segments) {
                    padded.append({qMax<qint64>(0, s - 300), qMin(d->durationMs, e + 300)});
                }
                d->chunks = FileChunks::plan(padded);
            } else {
                // Falha aberta: sem VAD, pedaços fixos de 30 s.
                for (qint64 s = 0; s < d->durationMs; s += 30'000) {
                    d->chunks.append({s, qMin(d->durationMs, s + 30'000)});
                }
            }
            if (d->chunks.isEmpty()) {
                finish({false, QStringLiteral("Não há fala neste arquivo.")});
                return;
            }
            transcribeNext();
        });
    });
}

void FileTranscriptionJob::transcribeNext()
{
    if (!d->running) {
        return;
    }
    if (d->next >= d->chunks.size()) {
        FileTranscription out;
        out.ok = true;
        out.segments = FileChunks::merge(d->parts);
        QStringList texts;
        for (const auto &[c, r] : std::as_const(d->parts)) {
            if (!r.text.trimmed().isEmpty()) {
                texts << r.text.trimmed();
            }
            out.provider = r.provider;
            out.model = r.model;
        }
        out.text = texts.join(QLatin1Char(' '));
        finish(out);
        return;
    }
    const Chunk c = d->chunks.at(d->next);
    const int total = int(d->chunks.size());
    Q_EMIT progress(total > 1 ? QStringLiteral("Transcrevendo %1 de %2…").arg(d->next + 1).arg(total)
                              : QStringLiteral("Transcrevendo…"),
                    0.25 + 0.75 * double(d->next) / total);
    QString path = d->wav;
    if (!(c.startMs == 0 && c.endMs >= d->durationMs)) {
        path = d->work->filePath(QStringLiteral("pedaco-%1.wav").arg(d->next));
        QString err;
        if (!FileChunks::sliceWav(d->wav, path, c.startMs, c.endMs, &err)) {
            finish({false, QStringLiteral("Falha ao dividir o áudio.")});
            return;
        }
    }
    disconnect(d->finishedConn);
    disconnect(d->failedConn);
    d->finishedConn = connect(d->provider, &ITranscriptionProvider::finished, this, [this, c, path](const TranscriptionResult &r) {
        disconnect(d->finishedConn);
        disconnect(d->failedConn);
        if (path != d->wav) {
            QFile::remove(path);
        }
        d->parts.append({c, r});
        ++d->next;
        transcribeNext();
    });
    d->failedConn = connect(d->provider, &ITranscriptionProvider::failed, this, [this, c, path](const TranscriptionFailure &f) {
        disconnect(d->finishedConn);
        disconnect(d->failedConn);
        if (path != d->wav) {
            QFile::remove(path);
        }
        // Pedaço sem nada reconhecido não derruba o arquivo inteiro.
        if (f.kind == TranscriptionError::EmptyResult) {
            ++d->next;
            transcribeNext();
            return;
        }
        finish({false, f.message});
    });
    ITranscriptionProvider::Options o;
    o.language = d->language;
    d->provider->transcribe(path, o);
}

void FileTranscriptionJob::finish(FileTranscription result)
{
    if (!d->running) {
        return;
    }
    d->running = false;
    disconnect(d->finishedConn);
    disconnect(d->failedConn);
    result.durationMs = d->durationMs;
    result.elapsedMs = d->clock.elapsed();
    d->work.reset(); // apaga o WAV de trabalho
    if (result.ok) {
        Q_EMIT progress(QStringLiteral("Pronto"), 1.0);
    }
    auto cb = std::move(d->done);
    if (cb) {
        cb(result);
    }
}

void FileTranscriptionJob::cancel()
{
    if (!d->running) {
        return;
    }
    d->decoder->cancel();
    d->vad->cancel();
    d->provider->cancel();
    finish({false, QStringLiteral("Cancelado.")});
}

} // namespace surr
