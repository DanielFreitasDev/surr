#pragma once

#include "ModelCatalog.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class QNetworkAccessManager;

namespace surr {

/**
 * Installs a post-processing model from the catalog into Ollama (0.6).
 *
 * The steps, in this order:
 *
 *  1. `checking`: does Ollama answer (`GET /api/version`)? Without that,
 *     nothing is downloaded: it would be 3 GB with nowhere to go.
 *  2. Does Ollama already have the file (`HEAD /api/blobs/sha256:…` answers
 *     200)? Then skip to step 5. This happens when creation failed after the
 *     upload (an old Ollama, for example) and the person tries again.
 *  3. `downloading`: the file comes through the ModelDownloader, with the
 *     rules of every surr download (HTTPS, allowed hosts, resume, SHA-256),
 *     into the cache folder.
 *  4. `sending`: the file goes to Ollama (`POST /api/blobs/sha256:…`), which
 *     checks the sum again; then it leaves the cache, because Ollama keeps
 *     its own copy.
 *  5. `creating`: the model is born with the catalog recipe
 *     (`POST /api/create`: name, file, renderer, parser, parameters), the
 *     same as `ollama create -f Modelfile` (compared on 2026-12-02).
 *
 * End: `done`, `failed` (with a message for the screen) or `idle`
 * (cancelled). The states are stable text: they cross D-Bus to the window.
 *
 * One request at a time. The Ollama address is the profile's (`…/v1` or not).
 */
class LlmModelInstaller : public QObject
{
    Q_OBJECT
public:
    explicit LlmModelInstaller(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~LlmModelInstaller() override;

    void setCacheDirectory(const QString &dir);
    void setAllowedHosts(const QStringList &hosts);
    /// Tests only: the file may come from `http://127.0.0.1`.
    void setAllowLoopbackHttpForTesting(bool allow);

    /// False if a request is already running or the address is unusable
    /// (then with `stateChanged(..., "failed", ...)`). An empty @p fileUrl
    /// means the catalog address; any other is for tests only.
    bool start(const PostProcessModelEntry &entry, const QString &ollamaBaseUrl, const QUrl &fileUrl = QUrl());
    void cancel(const QString &id);
    bool isActive() const;
    /// The last state of each model requested in this run.
    QString state(const QString &id) const;
    QString message(const QString &id) const;

    /// The Ollama root from the profile address: without the `/v1` and the
    /// trailing slash; empty becomes `http://localhost:11434`.
    static QUrl ollamaRoot(const QString &baseUrl);

Q_SIGNALS:
    void stateChanged(const QString &id, const QString &state, const QString &message);
    /// Bytes of the current step (download or upload to Ollama).
    void progress(const QString &id, qint64 done, qint64 total);
    /// For the log: a stable code, with no user text.
    void failed(const QString &id, const QString &code);

private:
    void checkVersion();
    void checkBlob();
    void download();
    void send(const QString &path);
    void create();
    void reportProgress(qint64 done, qint64 total);
    void setState(const QString &state, const QString &message = QString());
    void fail(const QString &code, const QString &message);
    void finish(const QString &state, const QString &message);

    struct Private;
    Private *d;
};

} // namespace surr
