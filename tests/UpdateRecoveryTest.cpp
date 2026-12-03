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

/// Um banco com a versão de esquema @p version e um registro marcado @p tag.
bool makeDb(const QString &path, int version, const QString &tag)
{
    QDir().mkpath(QFileInfo(path).path());
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("teste-banco"));
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery q(db);
            ok = q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS marca (texto TEXT)"))
                && q.exec(QStringLiteral("INSERT INTO marca VALUES ('%1')").arg(tag))
                && q.exec(QStringLiteral("PRAGMA user_version = %1").arg(version));
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("teste-banco"));
    return ok;
}

/// Os registros de marca do banco em @p path.
QStringList tags(const QString &path)
{
    QStringList out;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("teste-leitura"));
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery q(db);
            q.exec(QStringLiteral("SELECT texto FROM marca"));
            while (q.next()) {
                out << q.value(0).toString();
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("teste-leitura"));
    return out;
}

} // namespace

/**
 * A marca de uma atualização que parou no meio (a unidade de boot desfez a
 * instalação, ou o supervisor morreu): o daemon que sobe depois a resolve
 * antes de abrir o histórico. Pastas XDG isoladas: nada do usuário.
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
    // O daemon novo sobe no meio da troca, com o supervisor vivo: a marca e a
    // cópia são dele, e nada se mexe.
    QVERIFY(makeDb(snapshot() + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("antes")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), snapshot(), ::getpid());
    QVERIFY(UpdateManager::resolvePendingUpdate().isEmpty());
    QVERIFY(QFileInfo::exists(UpdateManager::pendingMarkerPath()));
    QVERIFY(QFileInfo::exists(snapshot()));
}

void UpdateRecoveryTest::bringsBackAMigratedHistory()
{
    // A versão nova migrou o banco e o boot voltou a instalação: esta versão o
    // abriria só para leitura. A cópia de antes da troca volta.
    QVERIFY(makeDb(snapshot() + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("antes")));
    QVERIFY(makeDb(db(), HistoryStore::kSchemaVersion + 1, QStringLiteral("migrado")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), snapshot(), 0);
    const QString message = UpdateManager::resolvePendingUpdate();
    QVERIFY2(message.contains(QStringLiteral("interrompida")), qPrintable(message));
    QVERIFY(message.contains(QStringLiteral(SURR_VERSION_STRING)));
    QCOMPARE(HistoryStore::schemaVersionAt(db()), HistoryStore::kSchemaVersion);
    QCOMPARE(tags(db()), QStringList{QStringLiteral("antes")});
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
    QVERIFY(!QFileInfo::exists(QFileInfo(snapshot()).path())); // a cópia, com texto ditado, sai
}

void UpdateRecoveryTest::keepsTheHistoryWhenTheSchemaDidNotChange()
{
    QVERIFY(makeDb(snapshot() + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("antes")));
    QVERIFY(makeDb(db(), HistoryStore::kSchemaVersion, QStringLiteral("ditado-na-versao-nova")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), snapshot(), 0);
    QVERIFY(!UpdateManager::resolvePendingUpdate().isEmpty());
    // Sem migração, o que foi ditado na versão nova fica.
    QCOMPARE(tags(db()), QStringList{QStringLiteral("ditado-na-versao-nova")});
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
}

void UpdateRecoveryTest::neverDeletesOutsideTheUpdateCache()
{
    // A marca mora numa pasta do usuário: apontando para outro lugar, nada lá
    // é apagado nem copiado de volta.
    const QString elsewhere = m_xdg->filePath(QStringLiteral("importante/historico"));
    QVERIFY(makeDb(elsewhere + QLatin1Char('/') + HistoryStore::databaseFileName(), HistoryStore::kSchemaVersion,
                   QStringLiteral("de-fora")));
    QVERIFY(makeDb(db(), HistoryStore::kSchemaVersion + 1, QStringLiteral("migrado")));
    writeMarker(QStringLiteral(SURR_VERSION_STRING "-1"), QStringLiteral("9.9.9-1"), elsewhere, 0);
    UpdateManager::resolvePendingUpdate();
    QVERIFY(QFileInfo::exists(elsewhere + QLatin1Char('/') + HistoryStore::databaseFileName()));
    QCOMPARE(tags(db()), QStringList{QStringLiteral("migrado")});
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
}

void UpdateRecoveryTest::announcesAnUpdateThatFinished()
{
    // O supervisor morreu depois de confirmar: a versão nova é esta.
    writeMarker(QStringLiteral("0.0.1-1"), QStringLiteral(SURR_VERSION_STRING "-1"), snapshot(), 0);
    const QString message = UpdateManager::resolvePendingUpdate();
    QCOMPARE(message, QStringLiteral("Surr atualizado para a versão " SURR_VERSION_STRING "."));
    QVERIFY(!QFileInfo::exists(UpdateManager::pendingMarkerPath()));
}

QTEST_GUILESS_MAIN(UpdateRecoveryTest)
#include "UpdateRecoveryTest.moc"
