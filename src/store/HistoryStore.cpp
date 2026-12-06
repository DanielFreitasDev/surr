#include "HistoryStore.h"

#include "StoreDebug.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QStringList>
#include <QTimeZone>
#include <QVariant>

#include <atomic>
#include <tuple>

Q_LOGGING_CATEGORY(SURR_STORE, "surr.store", QtInfoMsg)

namespace surr {

namespace {
constexpr const char *kDbFile = "history.sqlite3";
constexpr const char *kColumns =
    "id, created_at, source, source_name, raw_text, final_text, post_processed, prompt_name, "
    "llm_provider, llm_model, provider, model, language, duration_ms, speech_ms, latency_ms, "
    "audio_file, favorite, status, error";

std::atomic<int> g_connectionCounter{0};

const QFileDevice::Permissions kFile0600 = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
const QFileDevice::Permissions kDir0700 = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;

QString isoUtc(const QDateTime &dt) { return dt.toUTC().toString(Qt::ISODateWithMs); }

/// A null QString becomes NULL in SQLite, and the text columns are NOT NULL.
QString text(const QString &s) { return s.isNull() ? QStringLiteral("") : s; }

HistoryEntry fromQuery(const QSqlQuery &q)
{
    HistoryEntry e;
    e.id = q.value(0).toLongLong();
    e.createdAt = QDateTime::fromString(q.value(1).toString(), Qt::ISODateWithMs);
    e.createdAt.setTimeZone(QTimeZone::UTC);
    e.source = q.value(2).toString();
    e.sourceName = q.value(3).toString();
    e.rawText = q.value(4).toString();
    e.finalText = q.value(5).toString();
    e.postProcessed = q.value(6).toBool();
    e.promptName = q.value(7).toString();
    e.llmProvider = q.value(8).toString();
    e.llmModel = q.value(9).toString();
    e.provider = q.value(10).toString();
    e.model = q.value(11).toString();
    e.language = q.value(12).toString();
    e.durationMs = q.value(13).toLongLong();
    e.speechMs = q.value(14).isNull() ? -1 : q.value(14).toLongLong();
    e.latencyMs = q.value(15).toLongLong();
    e.audioFile = q.value(16).toString();
    e.favorite = q.value(17).toBool();
    e.status = q.value(18).toString();
    e.error = q.value(19).toString();
    return e;
}

/// The search becomes a safe FTS5 query: each word in quotes (nothing the user
/// types is syntax), as a prefix, all of them required.
QString ftsQuery(const QString &text)
{
    QStringList parts;
    const QStringList words = text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (QString w : words) {
        w.remove(QLatin1Char('"'));
        if (!w.isEmpty()) {
            parts << QLatin1Char('"') + w + QStringLiteral("\"*");
        }
    }
    return parts.join(QLatin1Char(' '));
}
} // namespace

struct HistoryStore::Private {
    QString dir;
    QString connection;
    bool open = false;
    bool readOnly = false;
    int version = 0;
    mutable QString error;

    QSqlDatabase db() const { return QSqlDatabase::database(connection, false); }

    bool exec(QSqlQuery &q) const
    {
        if (!q.exec()) {
            error = q.lastError().text();
            qCWarning(SURR_STORE) << "history query failed:" << error;
            return false;
        }
        return true;
    }
    bool exec(const QString &sql) const
    {
        QSqlQuery q(db());
        if (!q.exec(sql)) {
            error = q.lastError().text();
            qCWarning(SURR_STORE) << "history command failed:" << error;
            return false;
        }
        return true;
    }
    void tightenPermissions() const
    {
        const QString base = dir + QLatin1Char('/') + QLatin1String(kDbFile);
        for (const QString &suffix : {QString(), QStringLiteral("-wal"), QStringLiteral("-shm")}) {
            if (QFile::exists(base + suffix)) {
                QFile::setPermissions(base + suffix, kFile0600);
            }
        }
    }
    /// Conditions and values of the filter, always as parameters.
    QString where(const HistoryFilter &f, QVariantList &values) const
    {
        QStringList conds;
        if (!f.status.isEmpty()) {
            conds << QStringLiteral("status = ?");
            values << f.status;
        }
        if (!f.source.isEmpty()) {
            conds << QStringLiteral("source = ?");
            values << f.source;
        }
        if (f.favoritesOnly) {
            conds << QStringLiteral("favorite = 1");
        }
        const QString fts = ftsQuery(f.query);
        if (!fts.isEmpty()) {
            conds << QStringLiteral("id IN (SELECT rowid FROM entries_fts WHERE entries_fts MATCH ?)");
            values << fts;
        }
        return conds.isEmpty() ? QString() : QStringLiteral(" WHERE ") + conds.join(QStringLiteral(" AND "));
    }
};

HistoryStore::HistoryStore(QObject *parent) : QObject(parent), d(new Private)
{
    d->connection = QStringLiteral("surr-history-%1").arg(g_connectionCounter.fetch_add(1));
}

HistoryStore::~HistoryStore()
{
    if (QSqlDatabase::contains(d->connection)) {
        {
            QSqlDatabase db = QSqlDatabase::database(d->connection, false);
            db.close();
        }
        QSqlDatabase::removeDatabase(d->connection);
    }
    delete d;
}

QString HistoryStore::defaultDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/surr");
}

bool HistoryStore::isOpen() const { return d->open; }
bool HistoryStore::isReadOnly() const { return d->readOnly; }
int HistoryStore::schemaVersion() const { return d->version; }
QString HistoryStore::lastError() const { return d->error; }
QString HistoryStore::databasePath() const { return d->dir + QLatin1Char('/') + QLatin1String(kDbFile); }

QString HistoryStore::databaseFileName() { return QLatin1String(kDbFile); }

int HistoryStore::schemaVersionAt(const QString &path)
{
    if (!QFileInfo(path).isFile()) {
        return -1;
    }
    // Own connection, read-only: opening through open() would create or migrate.
    static std::atomic<int> counter{0};
    const QString name = QStringLiteral("surr-schema-%1").arg(counter.fetch_add(1));
    int version = -1;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        db.setDatabaseName(path);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (db.open()) {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("PRAGMA user_version")) && q.next()) {
                version = q.value(0).toInt();
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    return version;
}
QString HistoryStore::recordingsDirectory() const { return d->dir + QStringLiteral("/recordings"); }

bool HistoryStore::open(const QString &directory)
{
    d->dir = directory;
    QDir().mkpath(directory);
    QFile::setPermissions(directory, kDir0700);
    QDir().mkpath(recordingsDirectory());
    QFile::setPermissions(recordingsDirectory(), kDir0700);

    const QString path = databasePath();
    // The file is born 0600 before SQLite touches it: this way it never
    // exists, not even for an instant, with the default permission (0644).
    if (!QFile::exists(path)) {
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.setPermissions(kFile0600);
            f.close();
        }
    }
    const bool writable = QFileInfo(path).isWritable();

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), d->connection);
    db.setDatabaseName(path);
    db.setConnectOptions(writable ? QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000")
                                  : QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000;QSQLITE_OPEN_READONLY"));
    if (!db.open()) {
        d->error = db.lastError().text();
        qCWarning(SURR_STORE) << "could not open the history:" << d->error;
        return false;
    }
    d->open = true;
    d->readOnly = !writable;
    d->exec(QStringLiteral("PRAGMA busy_timeout = 5000"));

    QSqlQuery v(db);
    v.prepare(QStringLiteral("PRAGMA user_version"));
    if (!d->exec(v) || !v.next()) {
        return false;
    }
    d->version = v.value(0).toInt();
    // The open query holds an implicit transaction; without closing it, the
    // "PRAGMA journal_mode = WAL" below fails ("cannot change into wal mode
    // from within a transaction" — measured in the test).
    v.finish();

    if (d->version > kSchemaVersion) {
        // Database of a newer surr version: reading is fine, touching is not.
        // Reopens read-only, so no write from this version damages the schema.
        qCWarning(SURR_STORE) << "the history uses schema version" << d->version << "; this surr version only reads it";
        db.close();
        db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000;QSQLITE_OPEN_READONLY"));
        if (!db.open()) {
            d->open = false;
            return false;
        }
        d->readOnly = true;
        return true;
    }
    if (d->readOnly) {
        return d->version == kSchemaVersion;
    }
    d->exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    d->exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    // Deleted text is overwritten with zeros, not left in a free page of the
    // file (0.2 review: privacy of "delete").
    d->exec(QStringLiteral("PRAGMA secure_delete = ON"));
    if (d->version < kSchemaVersion && !migrate(d->version)) {
        return false;
    }
    d->tightenPermissions();
    return true;
}

bool HistoryStore::migrate(int from)
{
    QSqlDatabase db = d->db();
    if (!db.transaction()) {
        d->error = db.lastError().text();
        return false;
    }
    bool ok = true;
    if (from < 1) {
        ok = ok && d->exec(QStringLiteral(R"(
            CREATE TABLE entries (
                id             INTEGER PRIMARY KEY AUTOINCREMENT,
                created_at     TEXT    NOT NULL,
                source         TEXT    NOT NULL DEFAULT 'dictation' CHECK (source IN ('dictation', 'file')),
                source_name    TEXT    NOT NULL DEFAULT '',
                raw_text       TEXT    NOT NULL DEFAULT '',
                final_text     TEXT    NOT NULL DEFAULT '',
                post_processed INTEGER NOT NULL DEFAULT 0 CHECK (post_processed IN (0, 1)),
                prompt_name    TEXT    NOT NULL DEFAULT '',
                llm_provider   TEXT    NOT NULL DEFAULT '',
                llm_model      TEXT    NOT NULL DEFAULT '',
                provider       TEXT    NOT NULL DEFAULT '',
                model          TEXT    NOT NULL DEFAULT '',
                language       TEXT    NOT NULL DEFAULT '',
                duration_ms    INTEGER NOT NULL DEFAULT 0 CHECK (duration_ms >= 0),
                speech_ms      INTEGER,
                latency_ms     INTEGER NOT NULL DEFAULT 0 CHECK (latency_ms >= 0),
                audio_file     TEXT,
                favorite       INTEGER NOT NULL DEFAULT 0 CHECK (favorite IN (0, 1)),
                status         TEXT    NOT NULL DEFAULT 'ok' CHECK (status IN ('ok', 'failed', 'no_speech')),
                error          TEXT    NOT NULL DEFAULT ''
            ))"));
        ok = ok && d->exec(QStringLiteral("CREATE INDEX idx_entries_created_at ON entries (created_at)"));
        // Accent- and case-insensitive search: "itau" finds "Itaú". The content
        // lives in the main table; the triggers keep the index up to date.
        ok = ok && d->exec(QStringLiteral(
                       "CREATE VIRTUAL TABLE entries_fts USING fts5(raw_text, final_text, content='entries', "
                       "content_rowid='id', tokenize='unicode61 remove_diacritics 2')"));
        ok = ok && d->exec(QStringLiteral(
                       "CREATE TRIGGER entries_ai AFTER INSERT ON entries BEGIN "
                       "INSERT INTO entries_fts(rowid, raw_text, final_text) VALUES (new.id, new.raw_text, new.final_text); END"));
        ok = ok && d->exec(QStringLiteral(
                       "CREATE TRIGGER entries_ad AFTER DELETE ON entries BEGIN "
                       "INSERT INTO entries_fts(entries_fts, rowid, raw_text, final_text) VALUES ('delete', old.id, old.raw_text, old.final_text); END"));
        ok = ok && d->exec(QStringLiteral(
                       "CREATE TRIGGER entries_au AFTER UPDATE OF raw_text, final_text ON entries BEGIN "
                       "INSERT INTO entries_fts(entries_fts, rowid, raw_text, final_text) VALUES ('delete', old.id, old.raw_text, old.final_text); "
                       "INSERT INTO entries_fts(rowid, raw_text, final_text) VALUES (new.id, new.raw_text, new.final_text); END"));
    }
    ok = ok && d->exec(QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion));
    if (!ok) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        d->error = db.lastError().text();
        return false;
    }
    qCInfo(SURR_STORE) << "history migrated from schema version" << from << "to" << kSchemaVersion;
    d->version = kSchemaVersion;
    return true;
}

qint64 HistoryStore::insert(const HistoryEntry &e)
{
    if (!d->open || d->readOnly) {
        d->error = QStringLiteral("history unavailable for writing");
        return 0;
    }
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral(
        "INSERT INTO entries (created_at, source, source_name, raw_text, final_text, post_processed, "
        "prompt_name, llm_provider, llm_model, provider, model, language, duration_ms, speech_ms, "
        "latency_ms, audio_file, favorite, status, error) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(isoUtc(e.createdAt.isValid() ? e.createdAt : QDateTime::currentDateTimeUtc()));
    q.addBindValue(text(e.source));
    q.addBindValue(text(e.sourceName));
    q.addBindValue(text(e.rawText));
    q.addBindValue(text(e.finalText));
    q.addBindValue(e.postProcessed ? 1 : 0);
    q.addBindValue(text(e.promptName));
    q.addBindValue(text(e.llmProvider));
    q.addBindValue(text(e.llmModel));
    q.addBindValue(text(e.provider));
    q.addBindValue(text(e.model));
    q.addBindValue(text(e.language));
    q.addBindValue(qMax<qint64>(0, e.durationMs));
    q.addBindValue(e.speechMs < 0 ? QVariant() : QVariant(e.speechMs));
    q.addBindValue(qMax<qint64>(0, e.latencyMs));
    q.addBindValue(e.audioFile.isEmpty() ? QVariant() : QVariant(e.audioFile));
    q.addBindValue(e.favorite ? 1 : 0);
    q.addBindValue(text(e.status));
    q.addBindValue(text(e.error));
    if (!d->exec(q)) {
        return 0;
    }
    d->tightenPermissions();
    return q.lastInsertId().toLongLong();
}

bool HistoryStore::update(const HistoryEntry &e)
{
    if (!d->open || d->readOnly || e.id <= 0) {
        return false;
    }
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral(
        "UPDATE entries SET raw_text = ?, final_text = ?, post_processed = ?, prompt_name = ?, "
        "llm_provider = ?, llm_model = ?, provider = ?, model = ?, language = ?, latency_ms = ?, "
        "audio_file = ?, favorite = ?, status = ?, error = ? WHERE id = ?"));
    q.addBindValue(text(e.rawText));
    q.addBindValue(text(e.finalText));
    q.addBindValue(e.postProcessed ? 1 : 0);
    q.addBindValue(text(e.promptName));
    q.addBindValue(text(e.llmProvider));
    q.addBindValue(text(e.llmModel));
    q.addBindValue(text(e.provider));
    q.addBindValue(text(e.model));
    q.addBindValue(text(e.language));
    q.addBindValue(qMax<qint64>(0, e.latencyMs));
    q.addBindValue(e.audioFile.isEmpty() ? QVariant() : QVariant(e.audioFile));
    q.addBindValue(e.favorite ? 1 : 0);
    q.addBindValue(text(e.status));
    q.addBindValue(text(e.error));
    q.addBindValue(e.id);
    return d->exec(q) && q.numRowsAffected() == 1;
}

HistoryEntry HistoryStore::get(qint64 id) const
{
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral("SELECT %1 FROM entries WHERE id = ?").arg(QLatin1String(kColumns)));
    q.addBindValue(id);
    if (d->open && d->exec(q) && q.next()) {
        return fromQuery(q);
    }
    return {};
}

QList<HistoryEntry> HistoryStore::list(const HistoryFilter &filter, int offset, int limit) const
{
    QList<HistoryEntry> out;
    if (!d->open) {
        return out;
    }
    QVariantList values;
    const QString where = d->where(filter, values);
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral("SELECT %1 FROM entries%2 ORDER BY created_at DESC, id DESC LIMIT ? OFFSET ?")
                  .arg(QLatin1String(kColumns), where));
    for (const QVariant &v : std::as_const(values)) {
        q.addBindValue(v);
    }
    q.addBindValue(qBound(1, limit, 1000));
    q.addBindValue(qMax(0, offset));
    if (d->exec(q)) {
        while (q.next()) {
            out.append(fromQuery(q));
        }
    }
    return out;
}

int HistoryStore::count(const HistoryFilter &filter) const
{
    if (!d->open) {
        return 0;
    }
    QVariantList values;
    const QString where = d->where(filter, values);
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM entries%1").arg(where));
    for (const QVariant &v : std::as_const(values)) {
        q.addBindValue(v);
    }
    return d->exec(q) && q.next() ? q.value(0).toInt() : 0;
}

HistoryEntry HistoryStore::lastOk() const
{
    HistoryFilter f;
    f.status = QStringLiteral("ok");
    // Dictation only: the transcription of a one-hour file is not "the last
    // transcription" the user wants to paste again.
    f.source = QStringLiteral("dictation");
    const QList<HistoryEntry> l = list(f, 0, 1);
    return l.isEmpty() ? HistoryEntry() : l.first();
}

bool HistoryStore::setFavorite(qint64 id, bool favorite)
{
    if (!d->open || d->readOnly) {
        return false;
    }
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral("UPDATE entries SET favorite = ? WHERE id = ?"));
    q.addBindValue(favorite ? 1 : 0);
    q.addBindValue(id);
    return d->exec(q) && q.numRowsAffected() == 1;
}

bool HistoryStore::remove(qint64 id)
{
    if (!d->open || d->readOnly) {
        return false;
    }
    const HistoryEntry e = get(id);
    QSqlQuery q(d->db());
    q.prepare(QStringLiteral("DELETE FROM entries WHERE id = ?"));
    q.addBindValue(id);
    if (!d->exec(q) || q.numRowsAffected() != 1) {
        return false;
    }
    if (!e.audioFile.isEmpty()) {
        QFile::remove(recordingPath(e.audioFile));
    }
    return true;
}

bool HistoryStore::removeAll()
{
    if (!d->open || d->readOnly) {
        return false;
    }
    if (!d->exec(QStringLiteral("DELETE FROM entries"))) {
        return false;
    }
    const QStringList files = QDir(recordingsDirectory()).entryList({QStringLiteral("*.wav")}, QDir::Files);
    for (const QString &f : files) {
        QFile::remove(recordingsDirectory() + QLatin1Char('/') + f);
    }
    // The database space only comes back with VACUUM; without it, the deleted
    // text would still be in the free pages of the file.
    d->exec(QStringLiteral("VACUUM"));
    // VACUUM goes through the WAL: without the checkpoint, the old pages stayed
    // in the -wal file until the next automatic checkpoint.
    d->exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE)"));
    return true;
}

QString HistoryStore::adoptRecording(const QString &wavPath, const QDateTime &when)
{
    if (!QFile::exists(wavPath)) {
        return {};
    }
    QDir().mkpath(recordingsDirectory());
    const QString base = when.toUTC().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    QString name = base + QStringLiteral(".wav");
    for (int i = 2; QFile::exists(recordingPath(name)); ++i) {
        name = base + QStringLiteral("-%1.wav").arg(i);
    }
    const QString target = recordingPath(name);
    // rename() fails across file systems (the cycle's WAV lives in the
    // runtime directory, on tmpfs); then copy and remove apply.
    if (!QFile::rename(wavPath, target)) {
        if (!QFile::copy(wavPath, target)) {
            d->error = QStringLiteral("could not store the recording");
            return {};
        }
        QFile::remove(wavPath);
    }
    QFile::setPermissions(target, kFile0600);
    return name;
}

QString HistoryStore::recordingPath(const QString &audioFile) const
{
    if (audioFile.isEmpty() || audioFile.contains(QLatin1Char('/')) || audioFile.contains(QLatin1String(".."))) {
        return {};
    }
    return recordingsDirectory() + QLatin1Char('/') + audioFile;
}

RetentionReport HistoryStore::applyRetention(const QDateTime &now, int textRetentionDays, int audioRetentionDays,
                                             qint64 audioMaxBytes)
{
    RetentionReport r;
    if (!d->open || d->readOnly) {
        return r;
    }
    auto dropAudio = [&](qint64 id, const QString &file) {
        const QString path = recordingPath(file);
        r.audioBytesFreed += QFileInfo(path).size();
        QFile::remove(path);
        QSqlQuery u(d->db());
        u.prepare(QStringLiteral("UPDATE entries SET audio_file = NULL WHERE id = ?"));
        u.addBindValue(id);
        d->exec(u);
        ++r.audiosRemoved;
    };

    // 1. Expired text (with its recording). Favorites stay.
    if (textRetentionDays > 0) {
        const QString limit = isoUtc(now.addDays(-textRetentionDays));
        QSqlQuery s(d->db());
        s.prepare(QStringLiteral("SELECT id, audio_file FROM entries WHERE favorite = 0 AND created_at < ?"));
        s.addBindValue(limit);
        if (d->exec(s)) {
            while (s.next()) {
                if (!s.value(1).isNull()) {
                    const QString path = recordingPath(s.value(1).toString());
                    r.audioBytesFreed += QFileInfo(path).size();
                    QFile::remove(path);
                    ++r.audiosRemoved;
                }
            }
        }
        QSqlQuery del(d->db());
        del.prepare(QStringLiteral("DELETE FROM entries WHERE favorite = 0 AND created_at < ?"));
        del.addBindValue(limit);
        if (d->exec(del)) {
            r.textsRemoved = del.numRowsAffected();
        }
    }

    // 2. Expired audio: the text stays, the recording goes.
    if (audioRetentionDays > 0) {
        QSqlQuery s(d->db());
        s.prepare(QStringLiteral(
            "SELECT id, audio_file FROM entries WHERE favorite = 0 AND audio_file IS NOT NULL AND created_at < ?"));
        s.addBindValue(isoUtc(now.addDays(-audioRetentionDays)));
        QList<QPair<qint64, QString>> old;
        if (d->exec(s)) {
            while (s.next()) {
                old.append({s.value(0).toLongLong(), s.value(1).toString()});
            }
        }
        for (const auto &[id, file] : std::as_const(old)) {
            dropAudio(id, file);
        }
    }

    // 3. Space cap: the oldest recordings go first.
    if (audioMaxBytes > 0) {
        QSqlQuery s(d->db());
        s.prepare(QStringLiteral(
            "SELECT id, audio_file, favorite FROM entries WHERE audio_file IS NOT NULL ORDER BY created_at ASC, id ASC"));
        QList<std::tuple<qint64, QString, bool, qint64>> all;
        qint64 total = 0;
        if (d->exec(s)) {
            while (s.next()) {
                const qint64 size = QFileInfo(recordingPath(s.value(1).toString())).size();
                total += size;
                all.append({s.value(0).toLongLong(), s.value(1).toString(), s.value(2).toBool(), size});
            }
        }
        for (const auto &[id, file, favorite, size] : std::as_const(all)) {
            if (total <= audioMaxBytes) {
                break;
            }
            if (favorite) {
                continue;
            }
            dropAudio(id, file);
            total -= size;
        }
    }
    if (r.textsRemoved || r.audiosRemoved) {
        qCInfo(SURR_STORE) << "retention:" << r.textsRemoved << "records and" << r.audiosRemoved
                           << "recordings deleted," << r.audioBytesFreed << "bytes";
    }
    return r;
}

} // namespace surr
