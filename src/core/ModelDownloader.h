#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class QNetworkAccessManager;

namespace surr {

/// What to download: address, destination and the checksum the file must have.
struct DownloadSpec {
    QString id;
    QUrl url;
    QString directory;
    QString fileName;
    qint64 bytes = 0;
    QString sha256;
};

/**
 * Downloads a model with resume, SHA-256 verification and a host list.
 *
 * A single path for every download (Handy has three, one of them without
 * checking the checksum). The rules:
 *
 *  - HTTPS only and allowed hosts only, including on every redirect;
 *  - the file grows as `<name>.part`; a drop leaves the `.part`, and the next
 *    `start()` continues from there with `Range` (what already exists is
 *    hashed again, off the main thread, so the final checksum covers the whole
 *    file);
 *  - the checksum is computed as the bytes arrive; only with the right size
 *    and checksum does the `.part` become the final file, by `rename`
 *    (atomic);
 *  - timeouts to connect (20 s) and to stall (60 s without bytes);
 *  - disk space checked before starting;
 *  - the proxy is the application's (`ProxyResolver` already applied it).
 *
 * Failure codes (stable): `bad_request`, `insecure`, `host_not_allowed`,
 * `redirect_refused`, `no_space`, `timeout`, `stalled`, `http`, `network`,
 * `size_mismatch`, `hash_mismatch`, `io`, `cancelled`.
 */
class ModelDownloader : public QObject
{
    Q_OBJECT
public:
    explicit ModelDownloader(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~ModelDownloader() override;

    void setAllowedHosts(const QStringList &hosts);
    void setConnectTimeoutMs(int ms);
    void setStallTimeoutMs(int ms);
    /// For tests only: accepts `http://127.0.0.1` as the **initial** address.
    /// Redirects still require HTTPS.
    void setAllowLoopbackHttpForTesting(bool allow);
    /// Extension accepted in the file name (default `.gguf`). The update
    /// (0.9) downloads `.deb` through the same path, with the same rules.
    void setFileSuffix(const QString &suffix);

    /// False (with `failed` emitted) if validation refuses before starting.
    bool start(const DownloadSpec &spec);
    void cancel(const QString &id);
    bool isActive(const QString &id) const;

Q_SIGNALS:
    void progress(const QString &id, qint64 received, qint64 total);
    /// Also signals a resume: @p offset > 0 when a `.part` was reused.
    void started(const QString &id, qint64 offset);
    void finished(const QString &id, const QString &path);
    void failed(const QString &id, const QString &code, const QString &message);

private:
    struct Job;
    void begin(Job *job);
    void fail(Job *job, const QString &code, const QString &message);
    void complete(Job *job);

    struct Private;
    Private *d;
};

} // namespace surr
