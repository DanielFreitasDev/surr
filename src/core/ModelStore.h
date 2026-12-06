#pragma once

#include "ModelCatalog.h"

#include <QObject>
#include <QString>
#include <QStringList>

namespace surr {

/**
 * The local models on disk (`~/.local/share/surr/models`).
 *
 * A catalog file only counts **after its SHA-256 is checked**: the right name
 * and size are not enough (an old truncated download "completed" by hand has
 * the right size). The check runs off the main thread and the result is noted
 * in a file next to it (`.verificados.json`, by size and date), so the daemon
 * does not reread 800 MB on every start.
 *
 * `.gguf` files that are not in the catalog ("standalone") are accepted as
 * they are: the user put them there on purpose, and there is no known sum to
 * check.
 */
class ModelStore : public QObject
{
    Q_OBJECT
public:
    /// Stable values: they cross D-Bus as text (`modelStates`).
    enum class State { Absent, Downloading, Verifying, Ready, Corrupt };
    Q_ENUM(State)

    ModelStore(ModelCatalog catalog, QString directory, QObject *parent = nullptr);
    ~ModelStore() override;

    /// `~/.local/share/surr/models`.
    static QString defaultDirectory();
    static QString stateName(State state);

    QString directory() const;
    const ModelCatalog &catalog() const;

    /// Rereads the folder. New catalog files enter `Verifying` and the sum is
    /// checked in the background.
    void refresh();

    State state(const QString &id) const;
    /// Path of the file ready to use; empty if it is not `Ready`.
    QString readyPath(const QString &id) const;
    /// The model's final file (whether it exists or not).
    QString filePath(const QString &id) const;
    /// Standalone models (`.gguf` outside the catalog), by file name.
    QStringList customModels() const;

    /// Deletes the file (and the `.part`, if any). False if it is downloading.
    bool remove(const QString &id);

    /// Copies into the folder a file that already exists elsewhere, **if** its
    /// sum matches that of a catalog model. Asynchronous: `imported` reports.
    void importFile(const QString &sourcePath);

    /// The downloader reports the start and end of a download through here.
    void setDownloading(const QString &id, bool downloading);
    /// The final file has just been checked by whoever wrote it.
    void markVerified(const QString &id);

Q_SIGNALS:
    void stateChanged(const QString &id, surr::ModelStore::State state);
    void imported(const QString &id, bool ok, const QString &message);

private:
    void verifyAsync(const QString &id);

    struct Private;
    Private *d;
};

/// SHA-256 of a file, in lowercase hexadecimal. Blocking: call it off the main
/// thread.
QString sha256OfFile(const QString &path);

} // namespace surr
