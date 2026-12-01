// Modelo de dados da página Histórico (F6.4): paginação, busca sem acento,
// filtros, favoritar, apagar, exportar e os estados da página. Tudo num XDG
// temporário: nada do usuário é lido nem gravado.
#include "PagesBackend.h"

#include "HistoryStore.h"
#include "SecretStore.h"
#include "Settings.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace surr;

class HistoryModelTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

    static QVariant role(HistoryModel &m, int row, const QByteArray &name)
    {
        const int r = m.roleNames().key(name, -1);
        return m.data(m.index(row), r);
    }

    void fill(int n)
    {
        HistoryStore store;
        QVERIFY(store.open());
        const QDateTime base = QDateTime::currentDateTimeUtc().addDays(-1);
        for (int i = 0; i < n; ++i) {
            HistoryEntry e;
            e.createdAt = base.addSecs(i);
            e.rawText = QStringLiteral("ditado numero %1").arg(i);
            e.finalText = i == 7 ? QStringLiteral("Reunião no Detran às três.") : QStringLiteral("Ditado número %1.").arg(i);
            e.provider = QStringLiteral("local");
            e.model = QStringLiteral("whisper-large-v3-turbo-q8_0");
            e.durationMs = 4000;
            e.status = i == 3 ? QStringLiteral("failed") : QStringLiteral("ok");
            if (i == 3) {
                e.finalText.clear();
                e.error = QStringLiteral("O serviço não respondeu.");
            }
            store.insert(e);
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_DATA_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("data"))));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("config"))));
        SecretStore::forceFileFallback(true);
    }

    void pagesFiltersAndActions()
    {
        Settings settings;
        SecretStore secrets;
        HistoryModel m(&settings, &secrets, nullptr);
        m.reload();
        QCOMPARE(m.state(), QStringLiteral("empty"));
        QCOMPARE(m.rowCount(), 0);

        fill(120);
        m.reload();
        QCOMPARE(m.state(), QStringLiteral("ready"));
        QCOMPARE(m.total(), 120);
        QCOMPARE(m.rowCount(), 50); // uma página
        QVERIFY(m.canLoadMore());
        m.loadMore();
        QCOMPARE(m.rowCount(), 100);
        m.loadMore();
        QCOMPARE(m.rowCount(), 120);
        QVERIFY(!m.canLoadMore());

        // Mais novo primeiro, com os papéis que a página usa.
        QCOMPARE(role(m, 0, "finalText").toString(), QStringLiteral("Ditado número 119."));
        QCOMPARE(role(m, 0, "modelName").toString(), QStringLiteral("whisper-large-v3-turbo-q8_0"));
        QCOMPARE(role(m, 0, "audioUrl").toString(), QString()); // sem gravação
        QVERIFY(!role(m, 0, "when").toString().isEmpty());

        // Busca sem acento e sem caixa.
        m.setQuery(QStringLiteral("reuniao detran"));
        QCOMPARE(m.total(), 1);
        QCOMPARE(role(m, 0, "finalText").toString(), QStringLiteral("Reunião no Detran às três."));
        m.setQuery(QStringLiteral("nada disso existe"));
        QCOMPARE(m.state(), QStringLiteral("empty"));
        m.setQuery(QString());

        // Filtro de situação, com a mensagem de erro no papel `failure`.
        m.setStatusFilter(QStringLiteral("failed"));
        QCOMPARE(m.total(), 1);
        QCOMPARE(role(m, 0, "failure").toString(), QStringLiteral("O serviço não respondeu."));
        m.setStatusFilter(QString());

        // Favoritar e filtrar favoritos.
        const qlonglong id = role(m, 0, "entryId").toLongLong();
        m.toggleFavorite(id);
        QVERIFY(role(m, 0, "favorite").toBool());
        m.setFavoritesOnly(true);
        QCOMPARE(m.total(), 1);
        m.setFavoritesOnly(false);

        // Exportar em Markdown.
        const QString md = m_dir.filePath(QStringLiteral("saida.md"));
        QVERIFY(m.exportEntry(id, QUrl::fromLocalFile(md).toString()));
        QFile f(md);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString content = QString::fromUtf8(f.readAll());
        QVERIFY(content.startsWith(QStringLiteral("# Ditado de ")));
        QVERIFY(content.contains(QStringLiteral("Ditado número 119.")));

        // Apagar um e apagar tudo.
        QSignalSpy notices(&m, &HistoryModel::notice);
        m.remove(id);
        QCOMPARE(m.total(), 119);
        m.removeAll();
        QCOMPARE(m.total(), 0);
        QCOMPARE(m.state(), QStringLiteral("empty"));
        QCOMPARE(notices.count(), 2);
    }
};

QTEST_MAIN(HistoryModelTest)
#include "HistoryModelTest.moc"
