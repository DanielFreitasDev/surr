// Lista da página Modelos locais (ModelsBackend::entries): todo registro chega
// à tela com os campos que a página lê, inclusive o modelo avulso (um .gguf
// posto à mão na pasta). Sem o "progress", o QML avisava "Unable to assign
// [undefined] to double" — visto no log do surr instalado em 2026-12-01.
// Tudo num XDG temporário, sem barramento de sessão: nada do usuário é lido.
#include "PagesBackend.h"

#include "ModelStore.h"
#include "SecretStore.h"
#include "SettingsWindow.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

class ModelsPageTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_DATA_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("data"))));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("config"))));
        // Sem daemon: a página pergunta os downloads em curso por D-Bus.
        const QByteArray noBus = QByteArray("unix:path=") + QFile::encodeName(m_dir.filePath(QStringLiteral("sem-dbus")));
        qputenv("DBUS_SESSION_BUS_ADDRESS", noBus);
        // A página lista as placas de vídeo pelo motor; aqui, um programa que
        // sai na hora, para o teste não esperar o Vulkan.
        qputenv("SURR_ENGINE", QFile::encodeName(QStandardPaths::findExecutable(QStringLiteral("false"))));
        SecretStore::forceFileFallback(true);
    }

    void customModelHasTheFieldsThePageReads()
    {
        const QString dir = ModelStore::defaultDirectory();
        QVERIFY(QDir().mkpath(dir));
        QFile custom(dir + QStringLiteral("/meu-modelo-avulso.gguf"));
        QVERIFY(custom.open(QIODevice::WriteOnly));
        custom.write("modelo avulso de teste");
        custom.close();

        SettingsBackend settings;
        ModelsBackend models(&settings);
        const QVariantList entries = models.entries();

        QVariantMap avulso;
        for (const QVariant &e : entries) {
            if (e.toMap().value(QStringLiteral("custom")).toBool()) {
                avulso = e.toMap();
            }
        }
        QVERIFY2(!avulso.isEmpty(), "o modelo avulso aparece na lista");
        QCOMPARE(avulso.value(QStringLiteral("progress")).typeId(), int(QMetaType::Double));
        QCOMPARE(avulso.value(QStringLiteral("progress")).toDouble(), 0.0);
        QCOMPARE(avulso.value(QStringLiteral("state")).toString(), QStringLiteral("ready"));

        // E nenhum registro, do catálogo ou avulso, sai sem os campos que o
        // QML liga a propriedades tipadas.
        for (const QVariant &e : entries) {
            const QVariantMap m = e.toMap();
            for (const char *key : {"id", "name", "state", "progress", "custom", "isDefault", "recommendedCpu"}) {
                QVERIFY2(m.contains(QString::fromLatin1(key)),
                         qPrintable(QStringLiteral("%1 sem \"%2\"").arg(m.value(QStringLiteral("id")).toString(),
                                                                         QString::fromLatin1(key))));
            }
        }

        // A consulta às placas de vídeo (o "false" acima) termina antes de a
        // página sair de cena: processo filho não fica órfão.
        QTRY_VERIFY(models.findChildren<QProcess *>().isEmpty());
    }
};

QTEST_MAIN(ModelsPageTest)
#include "ModelsPageTest.moc"
