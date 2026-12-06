#pragma once

#include "UpdateChecker.h"

#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace surr {

/**
 * Prepares the folder the root helper reads: `novo.json`, `novo.json.sig` and
 * `novo.deb` of the new version; `anterior.json`, `anterior.json.sig` and
 * `anterior.deb` of the installed version, which is the one to roll back to.
 *
 * Without the previous package verified there is no guaranteed rollback, and
 * the update does not start: it is the first thing fetched, before the
 * megabytes of the new one. The `.deb` files come through `ModelDownloader`
 * (https, hosts, SHA-256 and size from the signed manifest, resume and disk
 * space).
 *
 * Failure codes (stable): those of `UpdateChecker`, those of
 * `ModelDownloader`, `rollback_unavailable` and `io`.
 */
class UpdateDownloader : public QObject
{
    Q_OBJECT
public:
    explicit UpdateDownloader(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~UpdateDownloader() override;

    /// The same source as the check. The downloader has its own
    /// `UpdateChecker`: an hourly check in the middle of the download does not
    /// cancel the fetch of the rollback manifest.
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
