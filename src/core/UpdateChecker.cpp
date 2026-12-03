#include "UpdateChecker.h"

#include "ModelCatalog.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>

#include <memory>

namespace surr {

namespace {

constexpr qint64 kMaxSignatureBytes = 64 * 1024;
constexpr int kGpgvTimeoutMs = 30'000;
const QString kManifestName = QStringLiteral("surr-atualizacao.json");

bool isLoopback(const QUrl &url)
{
    return url.host() == QLatin1String("127.0.0.1") || url.host() == QLatin1String("localhost");
}

QString messageFor(const QString &code, const QString &detail = QString())
{
    if (code == QLatin1String("network")) {
        return QStringLiteral("Não foi possível consultar as versões do Surr agora (sem conexão).");
    }
    if (code == QLatin1String("timeout")) {
        return QStringLiteral("O GitHub demorou demais para responder.");
    }
    if (code == QLatin1String("not_published")) {
        return QStringLiteral("A versão mais nova ainda não terminou de ser publicada.");
    }
    if (code == QLatin1String("http")) {
        return QStringLiteral("O GitHub respondeu com o erro %1.").arg(detail);
    }
    if (code == QLatin1String("insecure") || code == QLatin1String("host_not_allowed")
        || code == QLatin1String("redirect_refused")) {
        return QStringLiteral("O endereço das versões não é o esperado; a consulta foi recusada.");
    }
    if (code == QLatin1String("too_large")) {
        return QStringLiteral("A resposta veio maior que o esperado; a consulta foi recusada.");
    }
    if (code == QLatin1String("manifest")) {
        return QStringLiteral("O manifesto da versão é inválido (%1).").arg(detail);
    }
    if (code == QLatin1String("signature")) {
        return QStringLiteral("A assinatura da versão não confere (%1); nada será instalado.").arg(detail);
    }
    if (code == QLatin1String("gpgv")) {
        return QStringLiteral("Não foi possível conferir a assinatura: %1.").arg(detail);
    }
    return detail;
}

UpdateCheck failure(const QString &code, const QString &detail = QString())
{
    UpdateCheck r;
    r.outcome = UpdateCheck::Outcome::Failed;
    r.code = code;
    r.message = messageFor(code, detail);
    return r;
}

} // namespace

UpdateSource UpdateSource::builtin()
{
    UpdateSource s;
    s.releasesUrl = QUrl(QStringLiteral(SURR_UPDATE_RELEASES_URL));
    s.allowLoopbackHttp = s.releasesUrl.scheme() == QLatin1String("http") && isLoopback(s.releasesUrl);
    // O download/… do GitHub redireciona para o armazenamento de arquivos
    // (release-assets, medido em 2026-12-03; objects, o nome anterior).
    s.allowedHosts = {s.releasesUrl.host(), QStringLiteral("release-assets.githubusercontent.com"),
                      QStringLiteral("objects.githubusercontent.com")};
    s.keyring = QFileInfo::exists(QStringLiteral(SURR_UPDATE_KEYRING_INSTALLED))
        ? QStringLiteral(SURR_UPDATE_KEYRING_INSTALLED)
        : QStringLiteral(SURR_UPDATE_KEYRING_SOURCE);
    s.trustedFingerprints = QStringLiteral(SURR_UPDATE_KEY_FINGERPRINTS).split(QLatin1Char(','));
    return s;
}

QUrl UpdateSource::latestManifestUrl() const
{
    return QUrl(releasesUrl.toString() + QStringLiteral("/latest/download/") + kManifestName);
}

QUrl UpdateSource::manifestUrl(const QString &appVersion) const
{
    return QUrl(releasesUrl.toString() + QStringLiteral("/download/v") + appVersion + QLatin1Char('/') + kManifestName);
}

QUrl UpdateSource::packageUrl(const ReleaseManifest &manifest) const
{
    return QUrl(releasesUrl.toString() + QStringLiteral("/download/v") + manifest.version + QLatin1Char('/')
                + manifest.packageFile);
}

QUrl UpdateSource::releasePage(const QString &appVersion) const
{
    return QUrl(releasesUrl.toString() + QStringLiteral("/tag/v") + appVersion);
}

struct UpdateChecker::Private {
    QNetworkAccessManager *nam = nullptr;
    UpdateSource source;
    /// Muda a cada cancelamento: resposta de uma rodada antiga é ignorada.
    quint64 generation = 0;
    QList<QPointer<QNetworkReply>> replies;
    QList<QPointer<QProcess>> processes;

    bool allowed(const QUrl &url) const
    {
        if (source.allowLoopbackHttp && url.scheme() == QLatin1String("http") && isLoopback(url)) {
            return true;
        }
        return url.scheme() == QLatin1String("https") && ModelCatalog::hostAllowed(url.host(), source.allowedHosts);
    }
};

UpdateChecker::UpdateChecker(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , d(new Private)
{
    d->nam = nam;
    d->source = UpdateSource::builtin();
}

UpdateChecker::~UpdateChecker()
{
    cancel();
    delete d;
}

void UpdateChecker::setSource(const UpdateSource &source) { d->source = source; }

const UpdateSource &UpdateChecker::source() const { return d->source; }

void UpdateChecker::cancel()
{
    ++d->generation;
    for (const QPointer<QNetworkReply> &reply : std::as_const(d->replies)) {
        if (reply) {
            reply->abort();
        }
    }
    for (const QPointer<QProcess> &process : std::as_const(d->processes)) {
        if (process) {
            process->kill();
        }
    }
    d->replies.clear();
    d->processes.clear();
}

namespace {

/// Busca pequena com as regras do surr; @p done recebe o corpo ou um código.
void fetch(UpdateChecker *owner, QNetworkAccessManager *nam, const UpdateSource &source,
           const std::function<bool(const QUrl &)> &allowed, QList<QPointer<QNetworkReply>> &replies, const QUrl &url,
           qint64 maxBytes, std::function<void(const QByteArray &, const QString &, const QString &)> done)
{
    if (!allowed(url)) {
        done({}, url.scheme() == QLatin1String("https") ? QStringLiteral("host_not_allowed") : QStringLiteral("insecure"),
             {});
        return;
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setTransferTimeout(source.timeoutMs);
    request.setHeader(QNetworkRequest::UserAgentHeader, QByteArray("surr/" SURR_VERSION_STRING));
    QNetworkReply *reply = nam->get(request);
    replies.append(reply);
    struct State {
        QByteArray body;
        QString abortCode;
    };
    auto state = std::make_shared<State>();
    QObject::connect(reply, &QNetworkReply::redirected, owner, [reply, state, allowed](const QUrl &to) {
        if (allowed(to)) {
            Q_EMIT reply->redirectAllowed();
        } else {
            state->abortCode = QStringLiteral("redirect_refused");
            reply->abort();
        }
    });
    QObject::connect(reply, &QNetworkReply::readyRead, owner, [reply, state, maxBytes] {
        state->body += reply->readAll();
        if (state->body.size() > maxBytes) {
            state->abortCode = QStringLiteral("too_large");
            reply->abort();
        }
    });
    QObject::connect(reply, &QNetworkReply::finished, owner, [reply, state, done] {
        reply->deleteLater();
        state->body += reply->readAll();
        if (!state->abortCode.isEmpty()) {
            done({}, state->abortCode, {});
            return;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::OperationCanceledError || reply->error() == QNetworkReply::TimeoutError) {
            // O setTransferTimeout encerra assim (o código depende da versão do Qt).
            done({}, QStringLiteral("timeout"), {});
        } else if (status == 404) {
            done({}, QStringLiteral("not_published"), {});
        } else if (status != 0 && status != 200) {
            done({}, QStringLiteral("http"), QString::number(status));
        } else if (reply->error() != QNetworkReply::NoError) {
            done({}, QStringLiteral("network"), reply->errorString());
        } else {
            done(state->body, {}, {});
        }
    });
}

} // namespace

void UpdateChecker::check(const QString &installedVersion, Done done)
{
    const quint64 generation = ++d->generation;
    auto allowed = [this](const QUrl &url) { return d->allowed(url); };
    auto stillCurrent = [this, generation] { return d->generation == generation; };

    fetch(this, d->nam, d->source, allowed, d->replies, d->source.latestManifestUrl(), ReleaseManifest::kMaxBytes,
          [this, installedVersion, done, allowed, stillCurrent](const QByteArray &body, const QString &code,
                                                                 const QString &detail) {
              if (!stillCurrent()) {
                  return;
              }
              if (!code.isEmpty()) {
                  done(failure(code, detail));
                  return;
              }
              QString why;
              const std::optional<ReleaseManifest> manifest = ReleaseManifest::parse(body, &why);
              if (!manifest) {
                  done(failure(QStringLiteral("manifest"), why));
                  return;
              }
              // Pacote instalado: compara a versão Debian (a revisão conta);
              // compilado: compara a do aplicativo.
              const bool debian = installedVersion.contains(QLatin1Char('-'));
              const QString candidate = debian ? manifest->packageVersion : manifest->version;
              if (ReleaseFormat::compareVersions(candidate, installedVersion) <= 0) {
                  UpdateCheck r;
                  r.outcome = UpdateCheck::Outcome::UpToDate;
                  r.latestVersion = manifest->version;
                  done(r);
                  return;
              }
              // A assinatura vem do endereço da própria versão: se outra release
              // sair entre os dois pedidos, ela ainda é a deste manifesto.
              const QUrl signatureUrl(d->source.manifestUrl(manifest->version).toString() + QStringLiteral(".sig"));
              fetch(this, d->nam, d->source, allowed, d->replies, signatureUrl, kMaxSignatureBytes,
                    [this, body, manifest, done, stillCurrent](const QByteArray &signature, const QString &code,
                                                                const QString &detail) {
                        if (!stillCurrent()) {
                            return;
                        }
                        if (!code.isEmpty()) {
                            done(failure(code, detail));
                            return;
                        }
                        verify(body, signature, [body, signature, manifest, done](const QString &problem) {
                            if (!problem.isEmpty()) {
                                const bool tool = problem.startsWith(QLatin1String("gpgv:"));
                                done(failure(tool ? QStringLiteral("gpgv") : QStringLiteral("signature"),
                                             tool ? problem.mid(5).trimmed() : problem));
                                return;
                            }
                            UpdateCheck r;
                            r.outcome = UpdateCheck::Outcome::Available;
                            r.latestVersion = manifest->version;
                            r.release = {*manifest, body, signature};
                            done(r);
                        });
                    });
          });
}

void UpdateChecker::fetchRelease(const QString &appVersion, Done done)
{
    const quint64 generation = ++d->generation;
    auto allowed = [this](const QUrl &url) { return d->allowed(url); };
    auto stillCurrent = [this, generation] { return d->generation == generation; };
    const QUrl manifestUrl = d->source.manifestUrl(appVersion);

    fetch(this, d->nam, d->source, allowed, d->replies, manifestUrl, ReleaseManifest::kMaxBytes,
          [this, appVersion, manifestUrl, done, allowed, stillCurrent](const QByteArray &body, const QString &code,
                                                                        const QString &detail) {
              if (!stillCurrent()) {
                  return;
              }
              if (!code.isEmpty()) {
                  done(failure(code, detail));
                  return;
              }
              fetch(this, d->nam, d->source, allowed, d->replies, QUrl(manifestUrl.toString() + QStringLiteral(".sig")),
                    kMaxSignatureBytes,
                    [this, appVersion, body, done, stillCurrent](const QByteArray &signature, const QString &code,
                                                                  const QString &detail) {
                        if (!stillCurrent()) {
                            return;
                        }
                        if (!code.isEmpty()) {
                            done(failure(code, detail));
                            return;
                        }
                        verify(body, signature, [appVersion, body, signature, done](const QString &problem) {
                            if (!problem.isEmpty()) {
                                const bool tool = problem.startsWith(QLatin1String("gpgv:"));
                                done(failure(tool ? QStringLiteral("gpgv") : QStringLiteral("signature"),
                                             tool ? problem.mid(5).trimmed() : problem));
                                return;
                            }
                            QString why;
                            const std::optional<ReleaseManifest> manifest = ReleaseManifest::parse(body, &why);
                            if (!manifest || manifest->version != appVersion) {
                                done(failure(QStringLiteral("manifest"),
                                             manifest ? QStringLiteral("é a %1, não a %2").arg(manifest->version, appVersion) : why));
                                return;
                            }
                            UpdateCheck r;
                            r.outcome = UpdateCheck::Outcome::Available;
                            r.latestVersion = manifest->version;
                            r.release = {*manifest, body, signature};
                            done(r);
                        });
                    });
          });
}

void UpdateChecker::verify(const QByteArray &manifest, const QByteArray &signature,
                           std::function<void(const QString &)> done)
{
    // Pasta própria para o gpgv: nada no ~/.gnupg do usuário.
    auto dir = std::make_shared<QTemporaryDir>();
    if (!dir->isValid()) {
        done(QStringLiteral("gpgv: sem pasta temporária"));
        return;
    }
    const QString data = dir->filePath(QStringLiteral("manifesto.json"));
    const QString sig = data + QStringLiteral(".sig");
    const QString home = dir->filePath(QStringLiteral("gnupg"));
    QFile dataFile(data);
    QFile sigFile(sig);
    if (!dataFile.open(QIODevice::WriteOnly) || dataFile.write(manifest) != manifest.size()
        || !sigFile.open(QIODevice::WriteOnly) || sigFile.write(signature) != signature.size()
        || !QDir().mkpath(home)) {
        done(QStringLiteral("gpgv: não deu para gravar os arquivos"));
        return;
    }
    dataFile.close();
    sigFile.close();
    QFile::setPermissions(home, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    auto *process = new QProcess(this);
    d->processes.append(process);
    QProcessEnvironment env;
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process->setProcessEnvironment(env);
    process->setProgram(d->source.gpgv);
    process->setArguments({QStringLiteral("--homedir"), home, QStringLiteral("--status-fd"), QStringLiteral("1"),
                           QStringLiteral("--keyring"), d->source.keyring, sig, data});
    const QStringList trusted = d->source.trustedFingerprints;
    auto answered = std::make_shared<bool>(false);
    auto finish = [process, dir, done, answered](const QString &problem) {
        if (*answered) {
            return;
        }
        *answered = true;
        process->deleteLater();
        done(problem);
    };
    connect(process, &QProcess::finished, this, [process, trusted, finish](int exitCode, QProcess::ExitStatus status) {
        const ReleaseFormat::SignatureCheck check = ReleaseFormat::checkGpgvStatus(
            status == QProcess::NormalExit ? exitCode : -1, process->readAllStandardOutput(), trusted);
        if (!check.valid) {
            qCWarning(SURR_APP) << "assinatura da atualização recusada:" << check.problem;
        }
        finish(check.valid ? QString() : check.problem);
    });
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finish(QStringLiteral("gpgv: o gpgv não pôde ser executado"));
        }
    });
    QTimer::singleShot(kGpgvTimeoutMs, process, [process] { process->kill(); });
    process->start();
}

} // namespace surr
