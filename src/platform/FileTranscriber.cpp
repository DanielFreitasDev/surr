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
#include "Services.h"
#include "SurrDebug.h"
#include "TextReplacer.h"
#include "VadAnalyzer.h"

#include <KLocalizedString>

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
        done({false, i18n("A file is already being transcribed.")});
        return;
    }
    delete d->provider;
    bool whole = false;
    QString problem;
    d->provider = Services::makeTranscriber(request.provider, request.model, *d->settings, *d->secrets, d->nam, this,
                                            &whole, &problem);
    if (!d->provider) {
        done({false, problem});
        return;
    }
    d->job = new FileTranscriptionJob(d->provider, d->vad, this);
    d->job->setWholeFile(whole);
    d->job->setLanguage(request.language.isEmpty() ? d->settings->language() : request.language);
    connect(d->job, &FileTranscriptionJob::progress, this, &FileTranscriber::progress);
    const QString input = request.input;
    const QString language = request.language.isEmpty() ? d->settings->language() : request.language;
    d->job->start(input, [this, input, language, done](const FileTranscription &raw) {
        FileTranscription r = raw;
        d->job->deleteLater();
        d->job = nullptr;
        if (r.ok) {
            // The same spelling corrections as dictation, on each segment.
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
                    e.language = language; // the request (--language) overrides the surrrc
                    e.durationMs = r.durationMs;
                    e.latencyMs = r.elapsedMs;
                    e.status = QStringLiteral("ok");
                    history.insert(e);
                }
            }
        }
        qCInfo(SURR_APP) << "file transcribed:" << (r.ok ? "ok" : "failed") << r.durationMs << "ms of audio in"
                         << r.elapsedMs << "ms;" << r.text.size() << "characters";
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
