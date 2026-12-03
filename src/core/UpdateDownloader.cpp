#include "UpdateDownloader.h"

#include "ModelDownloader.h"
#include "SurrDebug.h"

#include <QDir>
#include <QFile>

namespace surr {

namespace {

const QString kPrevious = QStringLiteral("anterior");
const QString kNext = QStringLiteral("novo");

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size();
}

} // namespace

struct UpdateDownloader::Private {
    UpdateChecker *checker = nullptr;
    ModelDownloader *downloader = nullptr;
    UpdateSource source;
    bool active = false;
    QString directory;
    QString installed;
    VerifiedRelease next;
    VerifiedRelease previous;
};

UpdateDownloader::UpdateDownloader(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , d(new Private)
{
    d->checker = new UpdateChecker(nam, this);
    d->downloader = new ModelDownloader(nam, this);
    d->downloader->setFileSuffix(QStringLiteral(".deb"));
    setSource(UpdateSource::builtin());

    connect(d->downloader, &ModelDownloader::progress, this, [this](const QString &id, qint64 received, qint64) {
        // O anterior vem primeiro; o total é a soma dos dois.
        const qint64 done = (id == kNext ? d->previous.manifest.bytes : 0) + received;
        Q_EMIT progress(done, d->previous.manifest.bytes + d->next.manifest.bytes);
    });
    connect(d->downloader, &ModelDownloader::finished, this, [this](const QString &id, const QString &) {
        if (!d->active) {
            return;
        }
        if (id == kPrevious) {
            const ReleaseManifest &m = d->next.manifest;
            d->downloader->start({kNext, d->source.packageUrl(m), d->directory, kNext + QStringLiteral(".deb"), m.bytes,
                                  m.sha256});
            return;
        }
        d->active = false;
        qCInfo(SURR_APP) << "atualização preparada:" << d->next.manifest.packageVersion << "e a volta"
                         << d->previous.manifest.packageVersion;
        Q_EMIT prepared(d->directory);
    });
    connect(d->downloader, &ModelDownloader::failed, this, [this](const QString &, const QString &code, const QString &) {
        if (d->active) {
            fail(code, code == QLatin1String("cancelled") ? QStringLiteral("O download da atualização foi cancelado.")
                                                          : QStringLiteral("O download da atualização falhou (%1).").arg(code));
        }
    });
}

UpdateDownloader::~UpdateDownloader()
{
    cancel();
    delete d;
}

void UpdateDownloader::setSource(const UpdateSource &source)
{
    d->source = source;
    d->checker->setSource(source);
    d->downloader->setAllowedHosts(source.allowedHosts);
    d->downloader->setAllowLoopbackHttpForTesting(source.allowLoopbackHttp);
}

bool UpdateDownloader::isActive() const { return d->active; }

void UpdateDownloader::cancel()
{
    if (!d->active) {
        return;
    }
    d->active = false;
    d->checker->cancel();
    d->downloader->cancel(kPrevious);
    d->downloader->cancel(kNext);
}

void UpdateDownloader::fail(const QString &code, const QString &message)
{
    const bool wasActive = d->active;
    d->active = false;
    d->checker->cancel();
    d->downloader->cancel(kPrevious);
    d->downloader->cancel(kNext);
    if (wasActive) {
        qCWarning(SURR_APP) << "a preparação da atualização falhou:" << code;
        Q_EMIT failed(code, message);
    }
}

void UpdateDownloader::prepare(const VerifiedRelease &release, const QString &installedPackageVersion,
                               const QString &directory)
{
    cancel();
    d->active = true;
    d->directory = directory;
    d->installed = installedPackageVersion;
    d->next = release;
    d->previous = {};

    if (!ReleaseFormat::isValidVersion(installedPackageVersion) || !installedPackageVersion.contains(QLatin1Char('-'))) {
        fail(QStringLiteral("rollback_unavailable"), QStringLiteral("A versão instalada não veio do pacote; não há como voltar."));
        return;
    }
    // Pasta só do usuário: o ajudante exige que os arquivos sejam dele.
    if (!QDir().mkpath(directory)
        || !QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        fail(QStringLiteral("io"), QStringLiteral("Não foi possível criar a pasta da atualização."));
        return;
    }
    // Os .deb completos de uma tentativa anterior saem (o .part fica, para a
    // retomada); os manifestos são regravados com os bytes conferidos agora.
    for (const QString &name : {QStringLiteral("novo.deb"), QStringLiteral("anterior.deb"), QStringLiteral("novo.json"),
                                QStringLiteral("novo.json.sig"), QStringLiteral("anterior.json"),
                                QStringLiteral("anterior.json.sig")}) {
        QFile::remove(directory + QLatin1Char('/') + name);
    }
    if (!writeFile(directory + QStringLiteral("/novo.json"), release.manifestBytes)
        || !writeFile(directory + QStringLiteral("/novo.json.sig"), release.signatureBytes)) {
        fail(QStringLiteral("io"), QStringLiteral("Não foi possível gravar o manifesto da versão nova."));
        return;
    }

    // Primeiro o que garante a volta: o manifesto assinado da versão instalada.
    const QString installed = installedPackageVersion;
    d->checker->fetchRelease(ReleaseFormat::upstreamVersion(installed), [this, installed](const UpdateCheck &r) {
        if (!d->active) {
            return;
        }
        const bool missing = r.outcome != UpdateCheck::Outcome::Available
            ? (r.code == QLatin1String("not_published") || r.code == QLatin1String("manifest"))
            : r.release.manifest.packageVersion != installed;
        if (missing) {
            fail(QStringLiteral("rollback_unavailable"),
                 QStringLiteral("A versão instalada (%1) não tem o pacote publicado na release dela. Sem ele não há como "
                                "voltar se algo falhar, então a atualização não começa; instale a versão nova à mão.")
                     .arg(installed));
            return;
        }
        if (r.outcome != UpdateCheck::Outcome::Available) {
            fail(r.code, r.message);
            return;
        }
        d->previous = r.release;
        if (!writeFile(d->directory + QStringLiteral("/anterior.json"), r.release.manifestBytes)
            || !writeFile(d->directory + QStringLiteral("/anterior.json.sig"), r.release.signatureBytes)) {
            fail(QStringLiteral("io"), QStringLiteral("Não foi possível gravar o manifesto da versão instalada."));
            return;
        }
        downloadPackages();
    });
}

void UpdateDownloader::downloadPackages()
{
    const ReleaseManifest &m = d->previous.manifest;
    if (!d->downloader->start({kPrevious, d->source.packageUrl(m), d->directory, kPrevious + QStringLiteral(".deb"),
                               m.bytes, m.sha256})) {
        // O start já emitiu failed, que virou fail().
        return;
    }
}

} // namespace surr
