#include "HistoryStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/**
 * O histórico em SQLite: criação, migração, concorrência, versão futura,
 * permissões, busca e retenção com relógio controlado.
 */
class HistoryStoreTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init() { dir.reset(new QTemporaryDir); }

    void createsFromScratchWithPrivatePermissions();
    void migratesAnEmptyVersionZeroDatabase();
    void twoConnectionsWriteConcurrently();
    void futureSchemaIsOpenedReadOnlyWithoutDamage();
    void searchIgnoresAccentsAndCase();
    void searchTextIsNeverSqlOrFtsSyntax();
    void filtersAndPagination();
    void retentionRemovesOldTextAndAudioButKeepsFavorites();
    void audioCapRemovesOldestFirst();
    void zeroMeansNeverDelete();
    void adoptRecordingIsPrivateAndRemoveDeletesIt();
    void removeAllClearsRecordings();

private:
    static HistoryEntry entry(const QString &text, const QDateTime &when, const QString &status = QStringLiteral("ok"))
    {
        HistoryEntry e;
        e.createdAt = when;
        e.rawText = text;
        e.finalText = text;
        e.provider = QStringLiteral("local");
        e.model = QStringLiteral("teste");
        e.status = status;
        e.durationMs = 1000;
        return e;
    }
    QString wav(const QString &name, int bytes = 32044)
    {
        const QString p = dir->filePath(name);
        QFile f(p);
        [[maybe_unused]] const bool ok = f.open(QIODevice::WriteOnly);
        f.write(QByteArray(bytes, '\0'));
        return p;
    }
    static QDateTime at(int day) { return QDateTime(QDate(2026, 1, 1).addDays(day), QTime(12, 0), QTimeZone::UTC); }

    std::unique_ptr<QTemporaryDir> dir;
};

void HistoryStoreTest::createsFromScratchWithPrivatePermissions()
{
    HistoryStore s;
    QVERIFY2(s.open(dir->filePath(QStringLiteral("surr"))), qPrintable(s.lastError()));
    QCOMPARE(s.schemaVersion(), HistoryStore::kSchemaVersion);
    QVERIFY(!s.isReadOnly());
    QVERIFY(s.insert(entry(QStringLiteral("olá"), at(0))) > 0);
    const auto perms = [](const QString &p) { return QFileInfo(p).permissions() & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther | QFile::ExeGroup | QFile::ExeOther); };
    QCOMPARE(perms(s.databasePath()), QFile::Permissions());
    QCOMPARE(perms(s.databasePath() + QStringLiteral("-wal")), QFile::Permissions());
    QCOMPARE(perms(dir->filePath(QStringLiteral("surr"))), QFile::Permissions());
    QCOMPARE(perms(s.recordingsDirectory()), QFile::Permissions());
}

void HistoryStoreTest::migratesAnEmptyVersionZeroDatabase()
{
    const QString d = dir->filePath(QStringLiteral("surr"));
    QDir().mkpath(d);
    {
        // Um arquivo SQLite que existe, mas sem esquema (user_version 0).
        auto db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("v0"));
        db.setDatabaseName(d + QStringLiteral("/history.sqlite3"));
        QVERIFY(db.open());
        QSqlQuery q(db);
        QVERIFY(q.exec(QStringLiteral("CREATE TABLE outra (x INTEGER)")));
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("v0"));
    HistoryStore s;
    QVERIFY(s.open(d));
    QCOMPARE(s.schemaVersion(), 1);
    QVERIFY(s.insert(entry(QStringLiteral("migrado"), at(1))) > 0);
    QCOMPARE(s.count({}), 1);
}

void HistoryStoreTest::twoConnectionsWriteConcurrently()
{
    const QString d = dir->filePath(QStringLiteral("surr"));
    HistoryStore daemon, window;
    QVERIFY(daemon.open(d));
    QVERIFY(window.open(d));
    for (int i = 0; i < 50; ++i) {
        QVERIFY(daemon.insert(entry(QStringLiteral("do daemon %1").arg(i), at(i))) > 0);
        const auto last = window.lastOk();
        QVERIFY(last.id > 0);
        QVERIFY(window.setFavorite(last.id, i % 2 == 0));
    }
    QCOMPARE(daemon.count({}), 50);
    QCOMPARE(window.count({}), 50);
}

void HistoryStoreTest::futureSchemaIsOpenedReadOnlyWithoutDamage()
{
    const QString d = dir->filePath(QStringLiteral("surr"));
    {
        HistoryStore s;
        QVERIFY(s.open(d));
        s.insert(entry(QStringLiteral("antigo"), at(0)));
    }
    {
        auto db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("futuro"));
        db.setDatabaseName(d + QStringLiteral("/history.sqlite3"));
        QVERIFY(db.open());
        QSqlQuery q(db);
        QVERIFY(q.exec(QStringLiteral("PRAGMA user_version = 7")));
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("futuro"));
    const QByteArray before = [&] { QFile f(d + QStringLiteral("/history.sqlite3")); f.open(QIODevice::ReadOnly); return f.readAll(); }();

    HistoryStore s;
    QVERIFY(s.open(d));
    QVERIFY(s.isReadOnly());
    QCOMPARE(s.schemaVersion(), 7);
    QCOMPARE(s.count({}), 1); // ainda lê
    QCOMPARE(s.insert(entry(QStringLiteral("novo"), at(1))), 0); // não escreve
    QVERIFY(!s.removeAll());
    const QByteArray after = [&] { QFile f(d + QStringLiteral("/history.sqlite3")); f.open(QIODevice::ReadOnly); return f.readAll(); }();
    QCOMPARE(after, before);
}

void HistoryStoreTest::searchIgnoresAccentsAndCase()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    s.insert(entry(QStringLiteral("Paguei no Itaú ontem"), at(0)));
    s.insert(entry(QStringLiteral("João mandou o órgão"), at(1)));
    s.insert(entry(QStringLiteral("nada a ver"), at(2)));
    HistoryFilter f;
    f.query = QStringLiteral("itau");
    QCOMPARE(s.count(f), 1);
    f.query = QStringLiteral("JOAO orgao");
    QCOMPARE(s.count(f), 1);
    f.query = QStringLiteral("pag"); // prefixo
    QCOMPARE(s.count(f), 1);
    f.query = QStringLiteral("inexistente");
    QCOMPARE(s.count(f), 0);
}

void HistoryStoreTest::searchTextIsNeverSqlOrFtsSyntax()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    s.insert(entry(QStringLiteral("texto qualquer"), at(0)));
    for (const char *evil : {"'; DROP TABLE entries; --", "\" OR 1=1", "NEAR(a b)", "texto*)", "-texto", "\"\""}) {
        HistoryFilter f;
        f.query = QString::fromLatin1(evil);
        [[maybe_unused]] const int n = s.count(f); // não pode quebrar nem apagar nada
        s.list(f, 0, 10);
    }
    QCOMPARE(s.count({}), 1);
}

void HistoryStoreTest::filtersAndPagination()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    for (int i = 0; i < 30; ++i) {
        s.insert(entry(QStringLiteral("item %1").arg(i), at(i), i % 3 == 0 ? QStringLiteral("failed") : QStringLiteral("ok")));
    }
    const auto page = s.list({}, 0, 10);
    QCOMPARE(page.size(), 10);
    QCOMPARE(page.first().rawText, QStringLiteral("item 29")); // mais novo primeiro
    QCOMPARE(s.list({}, 25, 10).size(), 5);
    HistoryFilter failed;
    failed.status = QStringLiteral("failed");
    QCOMPARE(s.count(failed), 10);
    QVERIFY(s.setFavorite(page.first().id, true));
    HistoryFilter fav;
    fav.favoritesOnly = true;
    QCOMPARE(s.count(fav), 1);
}

void HistoryStoreTest::retentionRemovesOldTextAndAudioButKeepsFavorites()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    // dia 0: velho; dia 300: médio; dia 395: recente. "Agora" = dia 400.
    auto add = [&](const QString &t, int day, bool fav) {
        HistoryEntry e = entry(t, at(day));
        e.audioFile = s.adoptRecording(wav(t + QStringLiteral(".wav")), at(day));
        e.favorite = fav;
        return s.insert(e);
    };
    const qint64 velho = add(QStringLiteral("velho"), 0, false);
    const qint64 velhoFav = add(QStringLiteral("velhofav"), 1, true);
    const qint64 medio = add(QStringLiteral("medio"), 300, false);
    const qint64 recente = add(QStringLiteral("recente"), 395, false);
    const QString audioVelho = s.recordingPath(s.get(velho).audioFile);
    const QString audioMedio = s.recordingPath(s.get(medio).audioFile);

    const RetentionReport r = s.applyRetention(at(400), 365, 30, 0);
    QCOMPARE(r.textsRemoved, 1);               // só o velho não favorito
    QCOMPARE(s.get(velho).id, 0);
    QVERIFY(!QFile::exists(audioVelho));
    QCOMPARE(s.get(velhoFav).id, velhoFav);    // favorito fica, com áudio
    QVERIFY(!s.get(velhoFav).audioFile.isEmpty());
    QVERIFY(s.get(medio).audioFile.isEmpty()); // texto fica, áudio de 100 dias sai
    QVERIFY(!QFile::exists(audioMedio));
    QVERIFY(!s.get(recente).audioFile.isEmpty());
}

void HistoryStoreTest::audioCapRemovesOldestFirst()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    QList<qint64> ids;
    for (int i = 0; i < 5; ++i) {
        HistoryEntry e = entry(QStringLiteral("a%1").arg(i), at(i));
        e.audioFile = s.adoptRecording(wav(QStringLiteral("a%1.wav").arg(i), 1000), at(i));
        ids << s.insert(e);
    }
    // 5 × 1000 bytes; teto de 2500: saem os três mais antigos.
    const RetentionReport r = s.applyRetention(at(10), 0, 0, 2500);
    QCOMPARE(r.audiosRemoved, 3);
    QVERIFY(s.get(ids[0]).audioFile.isEmpty());
    QVERIFY(s.get(ids[2]).audioFile.isEmpty());
    QVERIFY(!s.get(ids[3]).audioFile.isEmpty());
    QCOMPARE(s.count({}), 5); // nenhum texto sai pelo teto de áudio
}

void HistoryStoreTest::zeroMeansNeverDelete()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    HistoryEntry e = entry(QStringLiteral("antigo"), at(0));
    e.audioFile = s.adoptRecording(wav(QStringLiteral("x.wav")), at(0));
    const qint64 id = s.insert(e);
    const RetentionReport r = s.applyRetention(at(5000), 0, 0, 0);
    QCOMPARE(r.textsRemoved + r.audiosRemoved, 0);
    QVERIFY(!s.get(id).audioFile.isEmpty());
}

void HistoryStoreTest::adoptRecordingIsPrivateAndRemoveDeletesIt()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    const QString src = wav(QStringLiteral("ciclo.wav"));
    const QString name = s.adoptRecording(src, at(3));
    QVERIFY(!name.isEmpty());
    QVERIFY(!QFile::exists(src)); // movido, não copiado
    const QString path = s.recordingPath(name);
    QCOMPARE(QFileInfo(path).permissions() & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
    QVERIFY(s.recordingPath(QStringLiteral("../fora.wav")).isEmpty());
    HistoryEntry e = entry(QStringLiteral("com áudio"), at(3));
    e.audioFile = name;
    const qint64 id = s.insert(e);
    QVERIFY(s.remove(id));
    QVERIFY(!QFile::exists(path));
}

void HistoryStoreTest::removeAllClearsRecordings()
{
    HistoryStore s;
    QVERIFY(s.open(dir->filePath(QStringLiteral("surr"))));
    for (int i = 0; i < 3; ++i) {
        HistoryEntry e = entry(QStringLiteral("x"), at(i));
        e.audioFile = s.adoptRecording(wav(QStringLiteral("r%1.wav").arg(i)), at(i));
        s.insert(e);
    }
    QVERIFY(s.removeAll());
    QCOMPARE(s.count({}), 0);
    QCOMPARE(QDir(s.recordingsDirectory()).entryList({QStringLiteral("*.wav")}, QDir::Files).size(), 0);
}

QTEST_GUILESS_MAIN(HistoryStoreTest)
#include "HistoryStoreTest.moc"
