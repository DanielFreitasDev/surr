#pragma once

#include "UpdateChecker.h"

#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace surr {

/**
 * Prepara a pasta que o ajudante root lê: `novo.json`, `novo.json.sig` e
 * `novo.deb` da versão nova; `anterior.json`, `anterior.json.sig` e
 * `anterior.deb` da versão instalada, que é a da volta.
 *
 * Sem o pacote anterior conferido não há volta garantida, e a atualização não
 * começa: é a primeira coisa que se busca, antes dos megabytes da nova. Os
 * `.deb` vêm pelo `ModelDownloader` (https, hosts, SHA-256 e tamanho do
 * manifesto assinado, retomada e espaço em disco).
 *
 * Códigos de falha (estáveis): os do `UpdateChecker`, os do `ModelDownloader`,
 * `rollback_unavailable` e `io`.
 */
class UpdateDownloader : public QObject
{
    Q_OBJECT
public:
    explicit UpdateDownloader(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~UpdateDownloader() override;

    /// A mesma fonte da verificação. O downloader tem o próprio
    /// `UpdateChecker`: uma verificação de hora em hora no meio do download não
    /// cancela a busca do manifesto da volta.
    void setSource(const UpdateSource &source);
    void prepare(const VerifiedRelease &release, const QString &installedPackageVersion, const QString &directory);
    void cancel();
    bool isActive() const;

Q_SIGNALS:
    void progress(qint64 received, qint64 total);
    void prepared(const QString &directory);
    void failed(const QString &code, const QString &message);

private:
    void fail(const QString &code, const QString &message);
    void downloadPackages();

    struct Private;
    Private *d;
};

} // namespace surr
