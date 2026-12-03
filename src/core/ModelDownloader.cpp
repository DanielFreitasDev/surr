#include "ModelDownloader.h"

#include "ModelCatalog.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTimer>

#include <cstdio>
#include <memory>
#include <thread>

namespace surr {

namespace {
constexpr int kDefaultConnectTimeoutMs = 20'000;
constexpr int kDefaultStallTimeoutMs = 60'000;
/// Folga de disco além do que falta baixar: um disco cheio no meio do
/// download estraga mais do que o modelo (o histórico mora ao lado).
constexpr qint64 kDiskMarginBytes = 64LL * 1024 * 1024;

bool isLoopback(const QUrl &url)
{
    return url.host() == QLatin1String("127.0.0.1") || url.host() == QLatin1String("localhost");
}
} // namespace

struct ModelDownloader::Job {
    DownloadSpec spec;
    QString partPath;
    QString finalPath;
    QFile file;
    QCryptographicHash hash{QCryptographicHash::Sha256};
    qint64 offset = 0;   ///< bytes do .part aproveitados
    qint64 received = 0; ///< bytes recebidos nesta conexão
    QPointer<QNetworkReply> reply;
    QTimer *connectTimer = nullptr;
    bool gotHeaders = false;
    bool restartedFromZero = false;
    bool done = false;
    QString abortCode;    ///< motivo de um abort nosso
    QString abortMessage;
};

struct ModelDownloader::Private {
    QNetworkAccessManager *nam = nullptr;
    QStringList hosts{QStringLiteral("huggingface.co"), QStringLiteral("hf.co")};
    int connectTimeoutMs = kDefaultConnectTimeoutMs;
    int stallTimeoutMs = kDefaultStallTimeoutMs;
    bool allowLoopbackHttp = false;
    QString fileSuffix = QStringLiteral(".gguf");
    QHash<QString, Job *> jobs;
};

ModelDownloader::ModelDownloader(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->nam = nam;
}

ModelDownloader::~ModelDownloader()
{
    for (Job *job : std::as_const(d->jobs)) {
        job->done = true;
        if (job->reply) {
            job->reply->disconnect(this);
            job->reply->abort();
        }
        delete job;
    }
    delete d;
}

void ModelDownloader::setAllowedHosts(const QStringList &hosts) { d->hosts = hosts; }
void ModelDownloader::setConnectTimeoutMs(int ms) { d->connectTimeoutMs = ms; }
void ModelDownloader::setStallTimeoutMs(int ms) { d->stallTimeoutMs = ms; }
void ModelDownloader::setAllowLoopbackHttpForTesting(bool allow) { d->allowLoopbackHttp = allow; }

void ModelDownloader::setFileSuffix(const QString &suffix) { d->fileSuffix = suffix; }
bool ModelDownloader::isActive(const QString &id) const { return d->jobs.contains(id); }

bool ModelDownloader::start(const DownloadSpec &spec)
{
    if (d->jobs.contains(spec.id)) {
        return true;
    }
    auto refuse = [&](const char *code, const QString &message) {
        Q_EMIT failed(spec.id, QString::fromLatin1(code), message);
        return false;
    };
    static const QRegularExpression hex64(QStringLiteral("^[0-9a-f]{64}$"));
    if (spec.id.isEmpty() || spec.bytes <= 0 || !hex64.match(spec.sha256).hasMatch()
        || spec.directory.isEmpty()) {
        return refuse("bad_request", QStringLiteral("pedido de download incompleto"));
    }
    if (!ModelCatalog::safeFileName(spec.fileName, d->fileSuffix)) {
        return refuse("bad_request", QStringLiteral("nome de arquivo inseguro"));
    }
    const bool testLoopback = d->allowLoopbackHttp && spec.url.scheme() == QLatin1String("http")
        && isLoopback(spec.url);
    if (spec.url.scheme() != QLatin1String("https") && !testLoopback) {
        return refuse("insecure", QStringLiteral("só HTTPS é aceito"));
    }
    if (!testLoopback && !ModelCatalog::hostAllowed(spec.url.host(), d->hosts)) {
        return refuse("host_not_allowed", QStringLiteral("host fora da lista permitida"));
    }

    QDir().mkpath(spec.directory);
    auto *job = new Job;
    job->spec = spec;
    job->finalPath = spec.directory + QLatin1Char('/') + spec.fileName;
    job->partPath = job->finalPath + QStringLiteral(".part");

    qint64 existing = QFileInfo(job->partPath).size();
    if (existing > spec.bytes) {
        QFile::remove(job->partPath);
        existing = 0;
    }
    const qint64 free = QStorageInfo(spec.directory).bytesAvailable();
    if (free >= 0 && free < (spec.bytes - existing) + kDiskMarginBytes) {
        delete job;
        return refuse("no_space", QStringLiteral("espaço em disco insuficiente"));
    }
    d->jobs.insert(spec.id, job);

    if (existing == 0) {
        begin(job);
        return true;
    }
    // Retomada: os bytes que já estão no .part entram na soma antes dos novos.
    // Somar centenas de MB leva segundos, então isso roda fora da thread
    // principal.
    QPointer<ModelDownloader> self(this);
    const QString part = job->partPath;
    const QString id = spec.id;
    std::thread([self, part, id, existing] {
        auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
        QFile f(part);
        bool ok = f.open(QIODevice::ReadOnly);
        qint64 left = existing;
        while (ok && left > 0) {
            const QByteArray chunk = f.read(qMin<qint64>(left, 4 * 1024 * 1024));
            if (chunk.isEmpty()) {
                ok = false;
                break;
            }
            hash->addData(chunk);
            left -= chunk.size();
        }
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, id, hash, ok, existing] {
            if (!self) {
                return;
            }
            Job *job = self->d->jobs.value(id);
            if (!job || job->done) {
                return;
            }
            if (ok) {
                job->hash = std::move(*hash);
                job->offset = existing;
            } else {
                QFile::remove(job->partPath);
                job->offset = 0;
            }
            self->begin(job);
        }, Qt::QueuedConnection);
    }).detach();
    return true;
}

void ModelDownloader::begin(Job *job)
{
    Q_EMIT started(job->spec.id, job->offset);
    qCInfo(SURR_NET) << "baixando" << job->spec.id << "a partir de" << job->offset << "de"
                     << job->spec.bytes << "bytes";

    if (job->offset == job->spec.bytes) {
        complete(job);
        return;
    }

    job->file.setFileName(job->partPath);
    if (!job->file.open(QIODevice::WriteOnly | QIODevice::Append)) {
        fail(job, QStringLiteral("io"), QStringLiteral("não foi possível gravar o arquivo parcial"));
        return;
    }
    job->file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    job->received = 0;
    job->gotHeaders = false;

    QNetworkRequest req(job->spec.url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    req.setTransferTimeout(d->stallTimeoutMs);
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray("surr/" SURR_VERSION_STRING));
    if (job->offset > 0) {
        req.setRawHeader("Range", QByteArray("bytes=") + QByteArray::number(job->offset) + '-');
    }
    QNetworkReply *reply = d->nam->get(req);
    job->reply = reply;

    if (!job->connectTimer) {
        job->connectTimer = new QTimer(this);
        job->connectTimer->setSingleShot(true);
    }
    job->connectTimer->disconnect();
    connect(job->connectTimer, &QTimer::timeout, this, [this, job, reply] {
        if (!job->gotHeaders && job->reply == reply) {
            job->abortCode = QStringLiteral("timeout");
            job->abortMessage = QStringLiteral("o servidor não respondeu a tempo");
            reply->abort();
        }
    });
    job->connectTimer->start(d->connectTimeoutMs);

    connect(reply, &QNetworkReply::redirected, this, [this, job, reply](const QUrl &url) {
        // Cada salto é conferido: HTTPS sempre, host da lista sempre. O modo de
        // teste com HTTP local vale só para o endereço inicial.
        if (url.scheme() == QLatin1String("https") && ModelCatalog::hostAllowed(url.host(), d->hosts)) {
            Q_EMIT reply->redirectAllowed();
            return;
        }
        job->abortCode = QStringLiteral("redirect_refused");
        job->abortMessage = QStringLiteral("redirecionamento recusado: %1").arg(url.scheme() + QStringLiteral("://") + url.host());
        reply->abort();
    });

    connect(reply, &QNetworkReply::metaDataChanged, this, [this, job, reply] {
        const QVariant statusAttr = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
        if (!statusAttr.isValid() || job->gotHeaders) {
            return;
        }
        const int status = statusAttr.toInt();
        if (status >= 300 && status < 400) {
            return; // redirecionamento: quem decide é o `redirected`
        }
        job->gotHeaders = true;
        job->connectTimer->stop();
        if (status == 416) {
            job->abortCode = QStringLiteral("range");
            reply->abort();
            return;
        }
        if (status == 200 && job->offset > 0) {
            // O servidor ignorou o Range e mandou o arquivo inteiro: começa do
            // zero, senão o .part ficaria com o começo duplicado.
            job->file.resize(0);
            job->hash.reset();
            job->offset = 0;
        } else if (status == 206) {
            const QByteArray range = reply->rawHeader("Content-Range");
            const QByteArray expectedStart = QByteArray("bytes ") + QByteArray::number(job->offset) + '-';
            if (!range.startsWith(expectedStart)) {
                job->abortCode = QStringLiteral("range");
                reply->abort();
                return;
            }
        } else if (status != 200) {
            job->abortCode = QStringLiteral("http");
            job->abortMessage = QStringLiteral("o servidor respondeu %1").arg(status);
            reply->abort();
        }
    });

    connect(reply, &QNetworkReply::readyRead, this, [this, job, reply] {
        if (job->done || !job->gotHeaders) {
            return;
        }
        const QByteArray data = reply->readAll();
        if (job->offset + job->received + data.size() > job->spec.bytes) {
            job->abortCode = QStringLiteral("size_mismatch");
            job->abortMessage = QStringLiteral("o servidor mandou mais bytes que o esperado");
            reply->abort();
            return;
        }
        if (job->file.write(data) != data.size()) {
            job->abortCode = QStringLiteral("io");
            job->abortMessage = QStringLiteral("falha ao gravar (disco cheio?)");
            reply->abort();
            return;
        }
        job->hash.addData(data);
        job->received += data.size();
        Q_EMIT progress(job->spec.id, job->offset + job->received, job->spec.bytes);
    });

    connect(reply, &QNetworkReply::finished, this, [this, job, reply] {
        reply->deleteLater();
        if (job->done || job->reply != reply) {
            return;
        }
        job->connectTimer->stop();
        job->file.close();
        if (job->abortCode == QLatin1String("range")) {
            // O .part não casa com o arquivo do servidor: descarta e recomeça
            // uma vez do zero. Na segunda, desiste.
            job->abortCode.clear();
            if (job->restartedFromZero) {
                fail(job, QStringLiteral("http"), QStringLiteral("o servidor recusou a faixa pedida (416)"));
                return;
            }
            job->restartedFromZero = true;
            QFile::remove(job->partPath);
            job->hash.reset();
            job->offset = 0;
            begin(job);
            return;
        }
        if (!job->abortCode.isEmpty()) {
            fail(job, job->abortCode, job->abortMessage);
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            const bool stalled = reply->error() == QNetworkReply::TimeoutError
                || reply->error() == QNetworkReply::OperationCanceledError;
            fail(job, stalled ? QStringLiteral("stalled") : QStringLiteral("network"),
                 reply->errorString());
            return;
        }
        job->offset += job->received;
        job->received = 0;
        complete(job);
    });
}

void ModelDownloader::complete(Job *job)
{
    if (job->offset != job->spec.bytes) {
        fail(job, QStringLiteral("size_mismatch"),
             QStringLiteral("o arquivo chegou com %1 de %2 bytes").arg(job->offset).arg(job->spec.bytes));
        return;
    }
    const QString actual = QString::fromLatin1(job->hash.result().toHex());
    if (actual != job->spec.sha256) {
        // Soma errada não se retoma: o .part inteiro é suspeito.
        QFile::remove(job->partPath);
        fail(job, QStringLiteral("hash_mismatch"), QStringLiteral("o SHA-256 não confere com o catálogo"));
        return;
    }
    if (std::rename(QFile::encodeName(job->partPath).constData(),
                    QFile::encodeName(job->finalPath).constData()) != 0) {
        fail(job, QStringLiteral("io"), QStringLiteral("não foi possível mover o arquivo para o lugar final"));
        return;
    }
    QFile::setPermissions(job->finalPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    qCInfo(SURR_NET) << "modelo" << job->spec.id << "baixado e conferido";
    job->done = true;
    const QString id = job->spec.id, path = job->finalPath;
    d->jobs.remove(id);
    if (job->reply) {
        job->reply->disconnect(this);
        job->reply->abort();
        job->reply->deleteLater();
    }
    if (job->connectTimer) {
        job->connectTimer->stop();
        job->connectTimer->disconnect();
        job->connectTimer->deleteLater();
    }
    delete job;
    Q_EMIT finished(id, path);
}

void ModelDownloader::fail(Job *job, const QString &code, const QString &message)
{
    job->done = true;
    if (job->file.isOpen()) {
        job->file.close();
    }
    qCWarning(SURR_NET) << "download de" << job->spec.id << "falhou:" << code << message;
    const QString id = job->spec.id;
    d->jobs.remove(id);
    if (job->reply) {
        job->reply->disconnect(this);
        job->reply->abort();
        job->reply->deleteLater();
    }
    if (job->connectTimer) {
        job->connectTimer->stop();
        job->connectTimer->disconnect();
        job->connectTimer->deleteLater();
    }
    delete job;
    Q_EMIT failed(id, code, message);
}

void ModelDownloader::cancel(const QString &id)
{
    Job *job = d->jobs.value(id);
    if (!job) {
        return;
    }
    job->done = true;
    // Cancelar é desistir: o .part sai junto. Uma queda de rede, ao contrário,
    // deixa o .part para a retomada.
    if (job->file.isOpen()) {
        job->file.close();
    }
    QFile::remove(job->partPath);
    fail(job, QStringLiteral("cancelled"), QStringLiteral("download cancelado"));
}

} // namespace surr
