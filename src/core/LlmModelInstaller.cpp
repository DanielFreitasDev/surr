#include "LlmModelInstaller.h"

#include "ModelDownloader.h"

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
/// O Ollama local responde ao `/api/version` em milissegundos; 5 s cobrem
/// um servidor na rede de casa sem deixar a tela esperando à toa.
constexpr int kCheckTimeoutMs = 5'000;
/// Sem um byte enviado nesse tempo, o envio está travado. Depois do último
/// byte o Ollama ainda soma o arquivo antes de responder (3,3 GB: segundos).
constexpr int kSendStallMs = 120'000;
/// Criar a partir de um arquivo que o Ollama já tem levou menos de 1 s em
/// 2026-12-02; o prazo cobre disco lento e um Ollama ocupado.
constexpr int kCreateTimeoutMs = 300'000;
/// A mensagem de erro do Ollama vai para a tela; sem limite, uma resposta
/// estranha viraria um parágrafo.
constexpr int kMaxReasonChars = 200;
/// O progresso cruza o D-Bus até a janela. O envio ao Ollama local avisa a
/// cada pedaço escrito (milhares por segundo); 5 avisos por segundo bastam
/// para a barra andar.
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

    // O pedido em curso.
    bool active = false;
    bool cancelling = false;
    PostProcessModelEntry entry;
    QUrl root;
    QUrl fileUrl;
    QString version;
    /// O arquivo baixado, enquanto ele estiver no cache.
    QString downloaded;
    QPointer<QNetworkReply> reply;
    QElapsedTimer progressClock;

    // O último estado de cada modelo, para quem chega depois (a janela).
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
                fail(code, QStringLiteral("O download falhou: %1.").arg(message));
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
        setState(QStringLiteral("failed"),
                 QStringLiteral("O endereço do Ollama não serve: %1.").arg(ollamaBaseUrl.trimmed()));
        return false;
    }
    d->active = true;
    d->cancelling = false;
    d->root = root;
    d->fileUrl = fileUrl.isEmpty() ? entry.url() : fileUrl;
    d->version.clear();
    d->downloaded.clear();
    // Um arquivo final que sobrou de uma execução interrompida no envio não
    // tem a soma conferida nesta execução: sai, e o download recomeça.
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
        d->downloader->cancel(id); // responde com failed("cancelled")
    } else if (d->reply) {
        d->reply->abort(); // o finished vê o cancelling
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
                 QStringLiteral("O Ollama não respondeu em %1. Abra o Ollama (ou instale-o, em ollama.com) "
                                "e tente de novo.")
                     .arg(d->root.toString()));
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
                 QStringLiteral("O Ollama respondeu de um jeito inesperado (%1) ao conferir o arquivo.").arg(why));
        }
    });
}

void LlmModelInstaller::download()
{
    setState(QStringLiteral("downloading"));
    const DownloadSpec spec{d->entry.id, d->fileUrl, d->cacheDir, d->entry.file, d->entry.bytes, d->entry.sha256};
    // Se o downloader recusar, ele mesmo emite failed, que encerra o pedido.
    d->downloader->start(spec);
}

void LlmModelInstaller::send(const QString &path)
{
    setState(QStringLiteral("sending"));
    auto *file = new QFile(path);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        fail(QStringLiteral("io"), QStringLiteral("Não deu para ler o arquivo baixado."));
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
            fail(QStringLiteral("ollama_http"), QStringLiteral("O Ollama não aceitou o arquivo (%1).").arg(why));
            return;
        }
        // O Ollama guardou a cópia dele, conferida pela soma: a do cache sai.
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
            finish(QStringLiteral("done"), QStringLiteral("Instalado no Ollama como %1.").arg(d->entry.ollamaName));
            return;
        }
        QString why = o.value(QStringLiteral("error")).toString().left(kMaxReasonChars);
        if (why.isEmpty()) {
            why = status > 0 ? QStringLiteral("HTTP %1").arg(status) : r->errorString();
        }
        const QString who = d->version.isEmpty() ? QStringLiteral("O Ollama")
                                                 : QStringLiteral("O Ollama %1").arg(d->version);
        fail(QStringLiteral("ollama_error"),
             QStringLiteral("%1 não criou o modelo: %2. Se o Ollama for antigo, atualize-o e tente de novo: o "
                            "arquivo já está com ele, então não se baixa outra vez.")
                 .arg(who, why));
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
