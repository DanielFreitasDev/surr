#include "HistoryStore.h"
#include "UpdateManager.h"
#include "surr_config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include <unistd.h>

using namespace surr;

namespace {

/// A database with schema version @p version and one record marked @p tag.
bool makeDb(const QString &path, int version, const QString &tag)
{
    QDir().mkpath(QFileInfo(path).path());
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("test-db"));
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery q(db);
            ok = q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS mark (text TEXT)"))
                && q.exec(QStringLiteral("INSERT INTO mark VALUES ('%1')").arg(tag))
                && q.exec(QStringLiteral("PRAGMA user_version = %1").arg(version));
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("test-db"));
    return ok;
}

/// The mark records of the database at @p path.
QStringList tags(const QString &path)
{
    QStringList out;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("test-read"));
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery q(db);
            q.exec(QStringLiteral("SELECT text FROM mark"));
            while (q.next()) {
                out << q.value(0).toString();
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("test-read"));
    return out;
}

} // namespace

/**
 * The marker of an update that stopped halfway (the boot unit undid the
 * installation, or the supervisor died): the daemon that starts afterwards
 * resolves it before opening the history. Isolated XDG folders: nothing from
 * the user.
 */
class UpdateRecoveryTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void readsTheSchemaWithoutCreatingAnything();
    void noMarkerNoWork();
    void leavesAnUpdateInProgressAlone();
    void bringsBackAMigratedHistory();
    void keepsTheHistoryWhenTheSchemaDidNotChange();
    void neverDeletesOutsideTheUpdateCache();
    void announcesAnUpdateThatFinished();

private:
    void writeMarker(const QString &from, const QString &to, const QString &snapshot, qint64 pid);
    QString db() const { return HistoryStore::defaultDirectory() + QLatin1Char('/') + HistoryStore::databaseFileName(); }
    QString snapshot() const { return UpdateManager::cacheRoot() + QStringLiteral("/9.9.9/historico"); }

    std::unique_ptr<QTemporaryDir> m_xdg;
};

void UpdateRecoveryTest::init()
{
    m_xdg = std::make_unique<QTemporaryDir>();
    QVERIFY(m_xdg->isValid());
    qputenv("XDG_DATA_HOME", m_xdg->filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", m_xdg->filePath(QStringLiteral("cache")).toUtf8());
    QDir().mkpath(HistoryStore::defaultDirectory());
}

void UpdateRecoveryTest::cleanup() { m_xdg.reset(); }

void UpdateRecoveryTest::writeMarker(const QString &from, const QString &to, const QString &snap, qint64 pid)
{
    QFile f(UpdateManager::pendingMarkerPath());
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(QJsonObject{{QStringLiteral("from"), from},
                                      {QStringLiteral("to"), to},
                                      {QStringLiteral("snapshot"), snap},
                                      {QStringLiteral("supervisorPid"), pid}})
                .toJson());
}

void UpdateRecoveryTest::readsTheSchemaWithoutCreatingAnything()
{
    QCOMPARE(HistoryStore::schemaVersionAt(db()), -1);
    QVERIFY(!QFileInfo::exists(db()));
    QVERIFY(makeDb(db(), 7, QStringLiteral("x")));
    QCOMPARE(HistoryStore::schemaVersionAt(db()), 7);
}

void UpdateRecoveryTest::noMarkerNoWork()
{
    QVERIFY(UpdateManager::resolvePendingUpdate().isEmpty());
}

void UpdateRecoveryTest::leavesAnUpdateInProgressAlone()
{
    // The new daemon starts in the middle of the swap, with the supervisor
    // alive: the marker and the copy are its, and nothing is touched.
    QVERIFY(makeDb(snapshot() + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("before")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), snapshot(), ::getpid());
    QVERIFY(UpdateManager::resolvePendingUpdate().isEmpty());
    QVERIFY(QFileInfo::exists(UpdateManager::pendingMarkerPath()));
    QVERIFY(QFileInfo::exists(snapshot()));
}

void UpdateRecoveryTest::bringsBackAMigratedHistory()
{
    // The new version migrated the database and the boot undid the
    // installation: this version would open it read-only. The pre-swap copy
    // comes back.
    QVERIFY(makeDb(snapshot() + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("before")));
    QVERIFY(makeDb(db(), HistoryStore::kSchemaVersion + 1, QStringLiteral("migrated")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), snapshot(), 0);
    const QString message = UpdateManager::resolvePendingUpdate();
    QVERIFY2(message.contains(QStringLiteral("interrupted")), qPrintable(message));
    QVERIFY(message.contains(QStringLiteral(SURR_VERSION_STRING)));
    QCOMPARE(HistoryStore::schemaVersionAt(db()), HistoryStore::kSchemaVersion);
    QCOMPARE(tags(db()), QStringList{QStringLiteral("before")});
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
    QVERIFY(!QFileInfo::exists(QFileInfo(snapshot()).path())); // the copy, with dictated text, goes away
}

void UpdateRecoveryTest::keepsTheHistoryWhenTheSchemaDidNotChange()
{
    QVERIFY(makeDb(snapshot() + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("before")));
    QVERIFY(makeDb(db(), HistoryStore::kSchemaVersion, QStringLiteral("dictated-in-the-new-version")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), snapshot(), 0);
    QVERIFY(!UpdateManager::resolvePendingUpdate().isEmpty());
    // Without a migration, what was dictated in the new version stays.
    QCOMPARE(tags(db()), QStringList{QStringLiteral("dictated-in-the-new-version")});
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
}

void UpdateRecoveryTest::neverDeletesOutsideTheUpdateCache()
{
    // The marker lives in a user folder: pointing elsewhere, nothing there is
    // deleted or copied back.
    const QString elsewhere = m_xdg->filePath(QStringLiteral("important/history"));
    QVERIFY(makeDb(elsewhere + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("from-outside")));
    QVERIFY(makeDb(db(), HistoryStore::kSchemaVersion + 1, QStringLiteral("migrated")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), elsewhere, 0);
    UpdateManager::resolvePendingUpdate();
    QVERIFY(QFileInfo::exists(elsewhere + QLatin1Char('/') + HistoryStore::databaseFileName()));
    QCOMPARE(tags(db()), QStringList{QStringLiteral("migrated")});
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
}

void UpdateRecoveryTest::announcesAnUpdateThatFinished()
{
    // The supervisor died after confirming: the new version is this one.
    writeMarker(QStringLiteral("0.0.1-1"), QStringLiteral(SURR_VERSION_STRING "-1"), snapshot(), 0);
    const QString message = UpdateManager::resolvePendingUpdate();
    QCOMPARE(message, QStringLiteral("Surr updated to version " SURR_VERSION_STRING "."));
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
}

QTEST_GUILESS_MAIN(UpdateRecoveryTest)
#include "UpdateRecoveryTest.moc"
