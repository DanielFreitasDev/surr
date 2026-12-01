#include "FileTranscriber.h"

#include "CepifyProvider.h"
#include "CustomWords.h"
#include "EnginePaths.h"
#include "FileChunks.h"
#include "GroqProvider.h"
#include "HistoryStore.h"
#include "LocalProvider.h"
#include "ModelCatalog.h"
#include "ModelStore.h"
#include "SecretStore.h"
#include "Settings.h"
#include "SurrDebug.h"
#include "TextReplacer.h"
#include "VadAnalyzer.h"

#include <QFileInfo>
#include <QNetworkAccessManager>

namespace surr {

struct FileTranscriber::Private {
    Settings *settings = nullptr;
    SecretStore *secrets = nullptr;
    QNetworkAccessManager *nam = nullptr;
    ITranscriptionProvider *provider = nullptr;
    VadAnalyzer *vad = nullptr;
    FileTranscriptionJob *job = nullptr;
};

FileTranscriber::FileTranscriber(Settings *settings, SecretStore *secrets, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->settings = settings;
    d->secrets = secrets;
    d->nam = new QNetworkAccessManager(this);
    d->vad = new VadAnalyzer(this);
    d->vad->setEnginePath(EnginePaths::engine());
    d->vad->setModelPath(EnginePaths::vadModel());
}

FileTranscriber::~FileTranscriber() { delete d; }

bool FileTranscriber::isRunning() const { return d->job != nullptr; }

QString FileTranscriber::formatFromPath(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    return (ext == QLatin1String("md") || ext == QLatin1String("srt") || ext == QLatin1String("vtt")) ? ext
                                                                                                    : QStringLiteral("txt");
}

QString FileTranscriber::render(const FileTranscription &r, const QString &format, const QString &title)
{
    if (format == QLatin1String("srt")) {
        return FileChunks::toSrt(r.segments);
    }
    if (format == QLatin1String("vtt")) {
        return FileChunks::toVtt(r.segments);
    }
    if (format == QLatin1String("md")) {
        return FileChunks::toMarkdown(title, r.segments, r.text);
    }
    return FileChunks::toTxt(r.text);
}

void FileTranscriber::start(const FileRequest &request, std::function<void(const FileTranscription &)> done)
{
    if (d->job) {
        done({false, QStringLiteral("Já há um arquivo sendo transcrito.")});
        return;
    }
    const QString providerId = request.provider.isEmpty() ? d->settings->provider() : request.provider;
    delete d->provider;
    d->provider = nullptr;
    bool whole = false;
    if (providerId == QLatin1String(LocalProvider::kId)) {
        auto *p = new LocalProvider(this);
        ModelStore store(ModelCatalog::builtin(), ModelStore::defaultDirectory());
        store.refresh();
        const QString model = request.model.isEmpty() ? d->settings->localModel() : request.model;
        p->setEnginePath(EnginePaths::engine());
        // Só o arquivo conferido: um modelo do catálogo ainda sem SHA conferido
        // (ou corrompido) não é usado.
        const bool catalogModel = store.catalog().find(model) != nullptr;
        const QString path = store.filePath(model);
        const bool usable = catalogModel ? QFileInfo::exists(path) && store.state(model) != ModelStore::State::Corrupt
                                         : QFileInfo::exists(path);
        p->setModel(model, usable ? path : QString());
        p->setAccelerator(d->settings->localAccelerator());
        p->setThreads(d->settings->localThreads());
        p->setUnloadMinutes(0); // o processo é só para este arquivo
        d->provider = p;
        whole = true;
    } else if (providerId == QLatin1String(CepifyProvider::kId)) {
        auto *p = new CepifyProvider(d->nam, this);
        p->setBaseUrl(d->settings->cepifyBaseUrl());
        p->setApiKey(d->secrets->read(QLatin1String(SecretStore::kCepifyKey)));
        p->setTimeoutMs(5 * 60'000);
        d->provider = p;
    } else {
        auto *p = new GroqProvider(d->nam, this);
        p->setApiKey(d->secrets->groqApiKey());
        p->setTimeoutMs(5 * 60'000);
        d->provider = p;
    }
    if (!d->provider->isConfigured()) {
        done({false, providerId == QLatin1String("local")
                         ? QStringLiteral("O modelo ainda não foi baixado. Abra Configurações → Modelos locais.")
                         : QStringLiteral("O serviço escolhido não está configurado (endereço ou chave).")});
        return;
    }
    d->job = new FileTranscriptionJob(d->provider, d->vad, this);
    d->job->setWholeFile(whole);
    d->job->setLanguage(request.language.isEmpty() ? d->settings->language() : request.language);
    connect(d->job, &FileTranscriptionJob::progress, this, &FileTranscriber::progress);
    const QString input = request.input;
    d->job->start(input, [this, input, done](const FileTranscription &raw) {
        FileTranscription r = raw;
        d->job->deleteLater();
        d->job = nullptr;
        if (r.ok) {
            // As mesmas correções de grafia do ditado, em cada trecho.
            const CustomWords words(d->settings->customWords(), d->settings->customWordsThreshold());
            const TextReplacer replacer(d->settings->replacements());
            auto fix = [&](const QString &t) { return replacer.apply(words.apply(t)); };
            r.text = fix(r.text);
            for (TranscriptionSegment &s : r.segments) {
                s.text = fix(s.text);
            }
            if (d->settings->historyEnabled() && !d->settings->historyPaused()) {
                HistoryStore history;
                if (history.open()) {
                    HistoryEntry e;
                    e.createdAt = QDateTime::currentDateTimeUtc();
                    e.source = QStringLiteral("file");
                    e.sourceName = QFileInfo(input).fileName();
                    e.rawText = raw.text;
                    e.finalText = r.text;
                    e.provider = r.provider;
                    e.model = r.model;
                    e.language = d->settings->language();
                    e.durationMs = r.durationMs;
                    e.latencyMs = r.elapsedMs;
                    e.status = QStringLiteral("ok");
                    history.insert(e);
                }
            }
        }
        qCInfo(SURR_APP) << "arquivo transcrito:" << (r.ok ? "ok" : "falhou") << r.durationMs << "ms de áudio em"
                         << r.elapsedMs << "ms;" << r.text.size() << "caracteres";
        done(r);
    });
}

void FileTranscriber::cancel()
{
    if (d->job) {
        d->job->cancel();
    }
}

} // namespace surr
