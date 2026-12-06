// List of the Local models page (ModelsBackend::entries): every entry reaches
// the screen with the fields the page reads, including the standalone model (a
// .gguf placed by hand in the folder). Without "progress", QML warned "Unable
// to assign [undefined] to double", seen in the log of the installed surr on
// 2026-12-01.
// All in a temporary XDG, without a session bus: nothing of the user's is read.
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
        // No daemon: the page asks for the downloads in progress over D-Bus.
        const QByteArray noBus = QByteArray("unix:path=") + QFile::encodeName(m_dir.filePath(QStringLiteral("no-dbus")));
        qputenv("DBUS_SESSION_BUS_ADDRESS", noBus);
        // The page lists the graphics cards through the engine; here, a program
        // that exits at once, so the test does not wait for Vulkan.
        qputenv("SURR_ENGINE", QFile::encodeName(QStandardPaths::findExecutable(QStringLiteral("false"))));
        SecretStore::forceFileFallback(true);
    }

    void customModelHasTheFieldsThePageReads()
    {
        const QString dir = ModelStore::defaultDirectory();
        QVERIFY(QDir().mkpath(dir));
        QFile custom(dir + QStringLiteral("/my-standalone-model.gguf"));
        QVERIFY(custom.open(QIODevice::WriteOnly));
        custom.write("standalone test model");
        custom.close();

        SettingsBackend settings;
        ModelsBackend models(&settings);
        const QVariantList entries = models.entries();

        QVariantMap standalone;
        for (const QVariant &e : entries) {
            if (e.toMap().value(QStringLiteral("custom")).toBool()) {
                standalone = e.toMap();
            }
        }
        QVERIFY2(!standalone.isEmpty(), "the standalone model shows up in the list");
        QCOMPARE(standalone.value(QStringLiteral("progress")).typeId(), int(QMetaType::Double));
        QCOMPARE(standalone.value(QStringLiteral("progress")).toDouble(), 0.0);
        QCOMPARE(standalone.value(QStringLiteral("state")).toString(), QStringLiteral("ready"));

        // And no entry, from the catalog or standalone, comes out without the
        // fields QML binds to typed properties.
        for (const QVariant &e : entries) {
            const QVariantMap m = e.toMap();
            for (const char *key : {"id", "name", "state", "progress", "custom", "isDefault", "recommendedCpu"}) {
                QVERIFY2(m.contains(QString::fromLatin1(key)),
                         qPrintable(QStringLiteral("%1 lacks \"%2\"").arg(m.value(QStringLiteral("id")).toString(),
                                                                         QString::fromLatin1(key))));
            }
        }

        // The graphics card query (the "false" above) finishes before the page
        // goes away: a child process is not left orphaned.
        QTRY_VERIFY(models.findChildren<QProcess *>().isEmpty());
    }
};

QTEST_MAIN(ModelsPageTest)
#include "ModelsPageTest.moc"
