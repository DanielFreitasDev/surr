// LLM keys (F8.4): one per provider, in the secret store and never in surrrc.
// Runs with the file fallback in a temporary XDG: the test never touches the
// user's KWallet.
#include "SecretStore.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

class LlmKeysTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_DATA_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("data"))));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("config"))));
        QCoreApplication::setApplicationName(QStringLiteral("surr"));
        SecretStore::forceFileFallback(true);
    }

    void onePerProviderAndNeverInConfig()
    {
        QCOMPARE(SecretStore::llmKeyName(QStringLiteral("anthropic")), QStringLiteral("llm.anthropic.apiKey"));
        QVERIFY(SecretStore::llmKeyName(QStringLiteral("openai")) != SecretStore::llmKeyName(QStringLiteral("groq")));

        SecretStore a;
        QSignalSpy ready(&a, &SecretStore::readyChanged);
        a.open();
        QVERIFY(ready.count() == 1 || ready.wait(5000));
        QVERIFY(a.isUsingFallback());
        QVERIFY(a.write(SecretStore::llmKeyName(QStringLiteral("anthropic")), QStringLiteral("sk-ant-test-123")));
        QVERIFY(a.write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("sk-openai-test-456")));

        // Another process (the window writes, the daemon reads): refresh sees it.
        SecretStore b;
        QSignalSpy readyB(&b, &SecretStore::readyChanged);
        b.open();
        QVERIFY(readyB.count() == 1 || readyB.wait(5000));
        b.refresh();
        QCOMPARE(b.read(SecretStore::llmKeyName(QStringLiteral("anthropic"))), QStringLiteral("sk-ant-test-123"));
        QCOMPARE(b.read(SecretStore::llmKeyName(QStringLiteral("openai"))), QStringLiteral("sk-openai-test-456"));
        QVERIFY(!b.has(SecretStore::llmKeyName(QStringLiteral("groq"))));

        // The provider configuration goes to surrrc; the key never does.
        {
            Settings s;
            s.setPostProcessProvider(QStringLiteral("anthropic"));
            s.setPostProcessModel(QStringLiteral("anthropic"), QStringLiteral("claude-haiku-5-5"));
            s.save();
        }
        QDirIterator it(m_dir.filePath(QStringLiteral("config")), QDir::Files, QDirIterator::Subdirectories);
        int configs = 0;
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray content = f.readAll();
            QVERIFY2(!content.contains("sk-ant-test") && !content.contains("sk-openai-test"), qPrintable(f.fileName()));
            ++configs;
        }
        QVERIFY(configs >= 1);

        // Removing is per provider.
        QVERIFY(b.remove(SecretStore::llmKeyName(QStringLiteral("openai"))));
        QVERIFY(!b.has(SecretStore::llmKeyName(QStringLiteral("openai"))));
        QVERIFY(b.has(SecretStore::llmKeyName(QStringLiteral("anthropic"))));

        // The on-disk fallback is the user's only (0600).
        const QString secrets = m_dir.filePath(QStringLiteral("data/surr/secrets.json"));
        QVERIFY(QFile::exists(secrets));
        QCOMPARE(QFile::permissions(secrets) & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
    }
};

QTEST_GUILESS_MAIN(LlmKeysTest)
#include "LlmKeysTest.moc"
