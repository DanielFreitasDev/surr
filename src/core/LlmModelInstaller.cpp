#include "LlmModelInstaller.h"

#include "ModelDownloader.h"

#include <KLocalizedString>

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>

namespace surr {

namespace {
/// A local Ollama answers `/api/version` in milliseconds; 5 s covers a
/// server on the home network without leaving the screen waiting for nothing.
constexpr int kCheckTimeoutMs = 5'000;
/// With no byte sent in this time, the upload is stuck. After the last byte
/// Ollama still sums the file before answering (3.3 GB: seconds).
constexpr int kSendStallMs = 120'000;
/// Creating from a file Ollama already has took less than 1 s on
/// 2026-12-02; the limit covers a slow disk and a busy Ollama.
constexpr int kCreateTimeoutMs = 300'000;
/// Ollama's error message goes to the screen; without a limit, a strange
/// response would turn into a paragraph.
constexpr int kMaxReasonChars = 200;
/// Progress crosses D-Bus to the window. The upload to a local Ollama
/// reports every chunk written (thousands per second); 5 reports per second
/// are enough for the bar to move.
constexpr int kProgressEveryMs = 200;

QNetworkRequest request(const QUrl &url, int timeoutMs)
{
    QNetworkRequest req(url);
    req.setTransferTimeout(timeoutMs);
    return req;
}

int httpStatus(QNetworkReply *r) { return r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(); }
} // namespace

struct LlmModelInstaller::Private {
    QNetworkAccessManager *nam = nullptr;
    ModelDownloader *downloader = nullptr;
    QString cacheDir;

    // The request in progress.
    bool active = false;
    bool cancelling = false;
    PostProcessModelEntry entry;
    QUrl root;
    QUrl fileUrl;
    QString version;
    /// The downloaded file, while it is in the cache.
    QString downloaded;
    QPointer<QNetworkReply> reply;
    QElapsedTimer progressClock;

    // The last state of each model, for whoever arrives later (the window).
    QHash<QString, QString> states;
    QHash<QString, QString> messages;

    QUrl api(const QString &path) const
    {
        QUrl u = root;
        u.setPath(u.path() + path);
        return u;
    }
    QUrl blobUrl() const { return api(QStringLiteral("/api/blobs/sha256:") + entry.sha256); }
};

LlmModelInstaller::LlmModelInstaller(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->nam = nam;
    d->downloader = new ModelDownloader(nam, this);
    connect(d->downloader, &ModelDownloader::progress, this, [this](const QString &id, qint64 got, qint64 total) {
        if (d->active && id == d->entry.id) {
            reportProgress(got, total);
        }
    });
    connect(d->downloader, &ModelDownloader::finished, this, [this](const QString &id, const QString &path) {
        if (!d->active || id != d->entry.id) {
            return;
        }
        d->downloaded = path;
        if (d->cancelling) {
            finish(QStringLiteral("idle"), QString());
            return;
        }
        send(path);
    });
    connect(d->downloader, &ModelDownloader::failed, this,
            [this](const QString &id, const QString &code, const QString &message) {
                if (!d->active || id != d->entry.id) {
                    return;
                }
                if (code == QLatin1String("cancelled") || d->cancelling) {
                    finish(QStringLiteral("idle"), QString());
                    return;
                }
                fail(code, i18n("The download failed: %1.", message));
            });
}

LlmModelInstaller::~LlmModelInstaller() { delete d; }

void LlmModelInstaller::setCacheDirectory(const QString &dir) { d->cacheDir = dir; }
void LlmModelInstaller::setAllowedHosts(const QStringList &hosts) { d->downloader->setAllowedHosts(hosts); }
void LlmModelInstaller::setAllowLoopbackHttpForTesting(bool allow)
{
    d->downloader->setAllowLoopbackHttpForTesting(allow);
}

bool LlmModelInstaller::isActive() const { return d->active; }
QString LlmModelInstaller::state(const QString &id) const { return d->states.value(id, QStringLiteral("idle")); }
QString LlmModelInstaller::message(const QString &id) const { return d->messages.value(id); }

QUrl LlmModelInstaller::ollamaRoot(const QString &baseUrl)
{
    QString s = baseUrl.trimmed();
    if (s.isEmpty()) {
        s = QStringLiteral("http://localhost:11434");
    }
    while (s.endsWith(QLatin1Char('/'))) {
        s.chop(1);
    }
    if (s.endsWith(QLatin1String("/v1"))) {
        s.chop(3);
    }
    while (s.endsWith(QLatin1Char('/'))) {
        s.chop(1);
    }
    return QUrl(s);
}

bool LlmModelInstaller::start(const PostProcessModelEntry &entry, const QString &ollamaBaseUrl, const QUrl &fileUrl)
{
    if (d->active) {
        return false;
    }
    const QUrl root = ollamaRoot(ollamaBaseUrl);
    d->entry = entry;
    if (!root.isValid() || root.host().isEmpty()
        || (root.scheme() != QLatin1String("http") && root.scheme() != QLatin1String("https"))) {
        Q_EMIT failed(entry.id, QStringLiteral("bad_url"));
        setState(QStringLiteral("failed"), i18n("The Ollama address is not usable: %1.", ollamaBaseUrl.trimmed()));
        return false;
    }
    d->active = true;
    d->cancelling = false;
    d->root = root;
    d->fileUrl = fileUrl.isEmpty() ? entry.url() : fileUrl;
    d->version.clear();
    d->downloaded.clear();
    // A final file left over from a run interrupted during the upload has not
    // had its sum checked in this run: it goes, and the download starts over.
    if (!d->cacheDir.isEmpty()) {
        QFile::remove(d->cacheDir + QLatin1Char('/') + entry.file);
    }
    checkVersion();
    return true;
}

void LlmModelInstaller::cancel(const QString &id)
{
    if (!d->active || id != d->entry.id || d->cancelling) {
        return;
    }
    d->cancelling = true;
    if (d->downloader->isActive(id)) {
        d->downloader->cancel(id); // answers with failed("cancelled")
    } else if (d->reply) {
        d->reply->abort(); // finished sees the cancelling flag
    }
}

void LlmModelInstaller::checkVersion()
{
    setState(QStringLiteral("checking"));
    QNetworkReply *r = d->nam->get(request(d->api(QStringLiteral("/api/version")), kCheckTimeoutMs));
    d->reply = r;
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (d->cancelling) {
            finish(QStringLiteral("idle"), QString());
            return;
        }
        if (r->error() != QNetworkReply::NoError) {
            fail(QStringLiteral("ollama_unreachable"),
                 i18n("Ollama did not answer at %1. Open Ollama (or install it from ollama.com) and try again.",
                      d->root.toString()));
            return;
        }
        d->version = QJsonDocument::fromJson(r->readAll()).object().value(QStringLiteral("version")).toString();
        checkBlob();
    });
}

void LlmModelInstaller::checkBlob()
{
    QNetworkReply *r = d->nam->head(request(d->blobUrl(), kCheckTimeoutMs));
    d->reply = r;
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (d->cancelling) {
            finish(QStringLiteral("idle"), QString());
            return;
        }
        const int status = httpStatus(r);
        if (status == 200) {
            create();
        } else if (status == 404) {
            download();
        } else {
            const QString why = status > 0 ? QStringLiteral("HTTP %1").arg(status) : r->errorString();
            fail(QStringLiteral("ollama_http"),
                 i18n("Ollama answered in an unexpected way (%1) when checking the file.", why));
        }
    });
}

void LlmModelInstaller::download()
{
    setState(QStringLiteral("downloading"));
    const DownloadSpec spec{d->entry.id, d->fileUrl, d->cacheDir, d->entry.file, d->entry.bytes, d->entry.sha256};
    // If the downloader refuses, it emits failed itself, which ends the request.
    d->downloader->start(spec);
}

void LlmModelInstaller::send(const QString &path)
{
    setState(QStringLiteral("sending"));
    auto *file = new QFile(path);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        fail(QStringLiteral("io"), i18n("Could not read the downloaded file."));
        return;
    }
    QNetworkRequest req = request(d->blobUrl(), kSendStallMs);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    req.setHeader(QNetworkRequest::ContentLengthHeader, file->size());
    QNetworkReply *r = d->nam->post(req, file);
    file->setParent(r);
    d->reply = r;
    connect(r, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64 total) {
        if (total > 0) {
            reportProgress(sent, total);
        }
    });
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (d->cancelling) {
            finish(QStringLiteral("idle"), QString());
            return;
        }
        const int status = httpStatus(r);
        if (status != 200 && status != 201) {
            const QString why = status > 0 ? QStringLiteral("HTTP %1").arg(status) : r->errorString();
            fail(QStringLiteral("ollama_http"), i18n("Ollama did not accept the file (%1).", why));
            return;
        }
        // Ollama kept its own copy, checked by the sum: the cache one goes.
        QFile::remove(d->downloaded);
        d->downloaded.clear();
        create();
    });
}

void LlmModelInstaller::create()
{
    setState(QStringLiteral("creating"));
    QJsonObject body{
        {QStringLiteral("model"), d->entry.ollamaName},
        {QStringLiteral("files"), QJsonObject{{d->entry.file, QString(QStringLiteral("sha256:") + d->entry.sha256)}}},
        {QStringLiteral("stream"), false},
    };
    if (!d->entry.renderer.isEmpty()) {
        body.insert(QStringLiteral("renderer"), d->entry.renderer);
    }
    if (!d->entry.parser.isEmpty()) {
        body.insert(QStringLiteral("parser"), d->entry.parser);
    }
    if (!d->entry.parameters.isEmpty()) {
        body.insert(QStringLiteral("parameters"), d->entry.parameters);
    }
    QNetworkRequest req = request(d->api(QStringLiteral("/api/create")), kCreateTimeoutMs);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *r = d->nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    d->reply = r;
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (d->cancelling) {
            finish(QStringLiteral("idle"), QString());
            return;
        }
        const int status = httpStatus(r);
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        if (status == 200 && o.value(QStringLiteral("status")).toString() == QLatin1String("success")) {
            finish(QStringLiteral("done"), i18n("Installed in Ollama as %1.", d->entry.ollamaName));
            return;
        }
        QString why = o.value(QStringLiteral("error")).toString().left(kMaxReasonChars);
        if (why.isEmpty()) {
            why = status > 0 ? QStringLiteral("HTTP %1").arg(status) : r->errorString();
        }
        const QString text =
            d->version.isEmpty()
                ? i18n("Ollama did not create the model: %1. If Ollama is old, update it and try again: it "
                       "already has the file, so it is not downloaded again.",
                       why)
                : i18n("Ollama %1 did not create the model: %2. If Ollama is old, update it and try again: it "
                       "already has the file, so it is not downloaded again.",
                       d->version, why);
        fail(QStringLiteral("ollama_error"), text);
    });
}

void LlmModelInstaller::reportProgress(qint64 done, qint64 total)
{
    if (done < total && d->progressClock.isValid() && d->progressClock.elapsed() < kProgressEveryMs) {
        return;
    }
    d->progressClock.restart();
    Q_EMIT progress(d->entry.id, done, total);
}

void LlmModelInstaller::setState(const QString &state, const QString &message)
{
    d->states.insert(d->entry.id, state);
    d->messages.insert(d->entry.id, message);
    Q_EMIT stateChanged(d->entry.id, state, message);
}

void LlmModelInstaller::fail(const QString &code, const QString &message)
{
    Q_EMIT failed(d->entry.id, code);
    finish(QStringLiteral("failed"), message);
}

void LlmModelInstaller::finish(const QString &state, const QString &message)
{
    if (!d->downloaded.isEmpty()) {
        QFile::remove(d->downloaded);
        d->downloaded.clear();
    }
    d->active = false;
    d->cancelling = false;
    d->reply = nullptr;
    setState(state, message);
}

} // namespace surr
