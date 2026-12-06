#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

namespace surr {

/// One history record (Appendix D of the 0.2 plan, schema version 1).
struct HistoryEntry {
    qint64 id = 0;
    QDateTime createdAt;          ///< UTC; formatted only for display
    QString source = QStringLiteral("dictation"); ///< `dictation` or `file`
    QString sourceName;           ///< file name, when `file`
    QString rawText;              ///< what the model returned
    QString finalText;            ///< what was delivered
    bool postProcessed = false;
    QString promptName;
    QString llmProvider;
    QString llmModel;
    QString provider;             ///< transcription service (`groq`, `cepify`, `local`)
    QString model;
    QString language;
    qint64 durationMs = 0;        ///< audio duration
    qint64 speechMs = -1;         ///< speech measured by the VAD; −1 = not measured
    qint64 latencyMs = 0;
    QString audioFile;            ///< name relative to the recordings folder; empty = no audio
    bool favorite = false;
    QString status = QStringLiteral("ok"); ///< `ok`, `failed` or `no_speech`
    QString error;                ///< message for the user, when `failed`
};

/// List filter.
struct HistoryFilter {
    QString query;          ///< search in raw and final text, accent- and case-insensitive
    QString status;         ///< empty = all
    QString source;         ///< empty = all
    bool favoritesOnly = false;
};

/// What the cleanup did.
struct RetentionReport {
    int textsRemoved = 0;
    int audiosRemoved = 0;
    qint64 audioBytesFreed = 0;
};

/**
 * The history in SQLite (`~/.local/share/surr/history.sqlite3`) and the
 * recordings (`~/.local/share/surr/recordings/`).
 *
 * Rules (F6.1–F6.2 of the 0.2 plan):
 *  - schema versioned by `PRAGMA user_version`; migration in order, in a
 *    transaction; a database of a **future** version is opened read-only, so
 *    a 0.2 never damages the database of a newer version;
 *  - WAL mode and a 5 s `busy_timeout`: the daemon writes and the window
 *    reads at the same time;
 *  - queries are always parameterized;
 *  - database and recordings with permission `0600`, folders `0700`: it is
 *    the user's voice;
 *  - audio retention is separate from text retention; favorites are never
 *    deleted by the cleanup.
 *
 * Each instance opens its own connection (unique name). Errors never take
 * down the caller: the functions return false/empty and the reason is kept in
 * `lastError()` (technical, without dictated text).
 */
class HistoryStore : public QObject
{
    Q_OBJECT
public:
    static constexpr int kSchemaVersion = 1;

    explicit HistoryStore(QObject *parent = nullptr);
    ~HistoryStore() override;

    /// `~/.local/share/surr`.
    static QString defaultDirectory();
    /// Name of the database inside the folder (`history.sqlite3`; the WAL and SHM beside it).
    static QString databaseFileName();
    /// The schema version stored in the database at @p path, without creating,
    /// migrating or changing anything; −1 if it does not exist or cannot be
    /// read. The update (0.9) uses it to know whether the new version migrated
    /// the database before a rollback.
    static int schemaVersionAt(const QString &path);

    /// Opens (and creates or migrates) the database in @p directory. False on failure.
    bool open(const QString &directory = defaultDirectory());
    bool isOpen() const;
    /// Opened read-only (future schema version, or a file without write access).
    bool isReadOnly() const;
    int schemaVersion() const;
    QString lastError() const;
    QString databasePath() const;
    QString recordingsDirectory() const;

    /// Stores a new record; returns the id (0 on error).
    qint64 insert(const HistoryEntry &entry);
    bool update(const HistoryEntry &entry);
    HistoryEntry get(qint64 id) const;
    QList<HistoryEntry> list(const HistoryFilter &filter, int offset, int limit) const;
    int count(const HistoryFilter &filter) const;
    /// The last dictation (source `dictation`) with status `ok`, or an empty one.
    HistoryEntry lastOk() const;
    bool setFavorite(qint64 id, bool favorite);
    /// Deletes the record and its recording.
    bool remove(qint64 id);
    /// Deletes everything (records and recordings).
    bool removeAll();

    /// Moves (or copies) @p wavPath into the recordings folder, with a name
    /// derived from the date, and returns the relative name; empty on error.
    QString adoptRecording(const QString &wavPath, const QDateTime &when);
    /// Absolute path of a history recording.
    QString recordingPath(const QString &audioFile) const;

    /// Applies retention relative to @p now. Days 0 and cap 0 = no limit.
    RetentionReport applyRetention(const QDateTime &now, int textRetentionDays, int audioRetentionDays,
                                   qint64 audioMaxBytes);

private:
    bool migrate(int from);

    struct Private;
    Private *d;
};

} // namespace surr
