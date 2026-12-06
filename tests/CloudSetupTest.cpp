// Cloud configuration (0.8): the model and address of each provider, the 0.1.0
// contract (groqModel and cepifyBaseUrl still hold) and the key borrowed
// between Transcription and Post-processing. Runs with the file fallback in a
// temporary XDG: it never touches the user's KWallet or surrrc.
#include "CloudProvider.h"
#include "SecretStore.h"
#include "Services.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

class CloudSetupTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    SecretStore *m_secrets = nullptr;

    /// Starts each case with no configuration or key at all. Each case creates
    /// its own Settings: the previous one already saved and was destroyed.
    void wipe()
    {
        QFile::remove(m_dir.filePath(QStringLiteral("config/surrrc")));
        for (const QString &id : {QStringLiteral("groq"), QStringLiteral("cepify"), QStringLiteral("openai"),
                                  QStringLiteral("openrouter"), QStringLiteral("deepgram"), QStringLiteral("custom-openai")}) {
            m_secrets->remove(SecretStore::transcriptionKeyName(id));
            m_secrets->remove(SecretStore::llmKeyName(id));
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        qputenv("XDG_DATA_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("data"))));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_dir.filePath(QStringLiteral("config"))));
        qunsetenv("GROQ_API_KEY");
        QCoreApplication::setApplicationName(QStringLiteral("surr"));
        SecretStore::forceFileFallback(true);
        m_secrets = new SecretStore(this);
        QSignalSpy ready(m_secrets, &SecretStore::readyChanged);
        m_secrets->open();
        QVERIFY(ready.count() == 1 || ready.wait(5000));
    }

    void init() { wipe(); }

    void keyNamesStayWhereTheyWere()
    {
        // Whoever already had a Groq or custom server key loses nothing.
        QCOMPARE(SecretStore::transcriptionKeyName(QStringLiteral("groq")), QStringLiteral("groq.apiKey"));
        QCOMPARE(SecretStore::transcriptionKeyName(QStringLiteral("cepify")), QStringLiteral("cepify.apiKey"));
        QCOMPARE(SecretStore::transcriptionKeyName(QStringLiteral("openai")), QStringLiteral("stt.openai.apiKey"));
        QVERIFY(SecretStore::transcriptionKeyName(QStringLiteral("openai")) != SecretStore::llmKeyName(QStringLiteral("openai")));
    }

    void oldKeysKeepTheirMeaning()
    {
        Settings s;
        // The 0.1.0 contract: the defaults stay the same.
        QCOMPARE(s.provider(), QStringLiteral("groq"));
        QCOMPARE(s.transcriptionModel(QStringLiteral("groq")), QStringLiteral("whisper-large-v3-turbo"));
        s.setTranscriptionModel(QStringLiteral("groq"), QStringLiteral("whisper-large-v3"));
        QCOMPARE(s.groqModel(), QStringLiteral("whisper-large-v3"));
        s.setTranscriptionBaseUrl(QStringLiteral("cepify"), QStringLiteral("https://whisper.example.com"));
        QCOMPARE(s.cepifyBaseUrl(), QStringLiteral("https://whisper.example.com"));
        // The new ones store in each one's group, with the catalog default.
        QCOMPARE(s.transcriptionModel(QStringLiteral("openai")), QStringLiteral("gpt-transcribe"));
        s.setTranscriptionModel(QStringLiteral("openai"), QStringLiteral("whisper-1"));
        QCOMPARE(s.transcriptionModel(QStringLiteral("openai")), QStringLiteral("whisper-1"));
        QCOMPARE(s.transcriptionModel(QStringLiteral("custom")), QString());
    }

    void cloudProviderComesBackAfterLocal()
    {
        Settings s;
        // Whoever came from 0.7 on the custom server goes back to it on leaving Local.
        s.setProvider(QStringLiteral("cepify"));
        QCOMPARE(s.cloudProvider(), QStringLiteral("cepify"));
        s.setProvider(QStringLiteral("local"));
        s.setCloudProvider(QStringLiteral("openai"));
        QCOMPARE(s.cloudProvider(), QStringLiteral("openai"));
        // An id outside the catalog falls back to Groq, as it always did.
        s.setCloudProvider(QStringLiteral("provider-of-the-future"));
        QCOMPARE(Services::cloudProviderId(s), QStringLiteral("groq"));
    }

    void localKeepsTheCloudProviderOnDisk()
    {
        // Found in the 0.8 review: someone coming from 0.7 on the custom server,
        // with no `cloudProvider` saved, went through Local and came back on Groq.
        {
            // The surrrc as 0.7 left it: provider, no cloudProvider.
            QDir().mkpath(m_dir.filePath(QStringLiteral("config")));
            QFile f(m_dir.filePath(QStringLiteral("config/surrrc")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Transcription]\nprovider=cepify\n");
        }
        {
            Settings s;
            s.setProvider(QStringLiteral("local")); // only this: the window does not save cloudProvider
            s.save();
        }
        Settings reread;
        QCOMPARE(reread.provider(), QStringLiteral("local"));
        QCOMPARE(reread.cloudProvider(), QStringLiteral("cepify"));
        // Local again does not erase the memory.
        reread.setProvider(QStringLiteral("local"));
        QCOMPARE(reread.cloudProvider(), QStringLiteral("cepify"));
    }

    void ownKeyWins()
    {
        Settings s;
        QVERIFY(m_secrets->write(SecretStore::transcriptionKeyName(QStringLiteral("openai")), QStringLiteral("own")));
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("from-post")));
        const Services::ProviderKey k = Services::transcriptionKey(QStringLiteral("openai"), s, *m_secrets);
        QCOMPARE(k.key, QStringLiteral("own"));
        QCOMPARE(k.source, Services::KeySource::Own);
    }

    void borrowsFromPostProcessOnTheOfficialAddress()
    {
        Settings s;
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("from-post")));
        Services::ProviderKey k = Services::transcriptionKey(QStringLiteral("openai"), s, *m_secrets);
        QCOMPARE(k.key, QStringLiteral("from-post"));
        QCOMPARE(k.source, Services::KeySource::Borrowed);

        // With the address changed in Post-processing, the key there was made
        // for another host: it does not come along.
        s.setPostProcessBaseUrl(QStringLiteral("openai"), QStringLiteral("https://proxy.example.com/v1"));
        k = Services::transcriptionKey(QStringLiteral("openai"), s, *m_secrets);
        QVERIFY(k.key.isEmpty());
        QCOMPARE(k.source, Services::KeySource::None);
    }

    void postProcessBorrowsFromTranscription()
    {
        Settings s;
        QVERIFY(m_secrets->write(SecretStore::transcriptionKeyName(QStringLiteral("openrouter")), QStringLiteral("from-transcription")));
        QCOMPARE(Services::transcriptionKeyForLlm(QStringLiteral("openrouter"), s, *m_secrets), QStringLiteral("from-transcription"));
        // Groq, as since 0.2, through the usual key.
        QVERIFY(m_secrets->write(SecretStore::transcriptionKeyName(QStringLiteral("groq")), QStringLiteral("gsk-test")));
        QCOMPARE(Services::transcriptionKeyForLlm(QStringLiteral("groq"), s, *m_secrets), QStringLiteral("gsk-test"));
        // Address changed in Post-processing: nothing.
        s.setPostProcessBaseUrl(QStringLiteral("openrouter"), QStringLiteral("https://other.example.com/v1"));
        QVERIFY(Services::transcriptionKeyForLlm(QStringLiteral("openrouter"), s, *m_secrets).isEmpty());
        // A post-processing provider with no counterpart in transcription: nothing.
        QVERIFY(Services::transcriptionKeyForLlm(QStringLiteral("anthropic"), s, *m_secrets).isEmpty());
    }

    void borrowedKeyNeverComesBack()
    {
        Settings s;
        // Only the Post-processing one exists: Transcription borrows, and
        // Post-processing does not "take back" a borrowed one (it already has
        // its own).
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("from-post")));
        QVERIFY(Services::transcriptionKeyForLlm(QStringLiteral("openai"), s, *m_secrets).isEmpty());
    }

    void customServersNeverBorrow()
    {
        Settings s;
        for (const QString &llm : {QStringLiteral("openai"), QStringLiteral("groq"), QStringLiteral("custom-openai")}) {
            QVERIFY(m_secrets->write(SecretStore::llmKeyName(llm), QStringLiteral("from-post")));
        }
        QCOMPARE(Services::transcriptionKey(QStringLiteral("custom"), s, *m_secrets).source, Services::KeySource::None);
        QCOMPARE(Services::transcriptionKey(QStringLiteral("cepify"), s, *m_secrets).source, Services::KeySource::None);
        // A provider with no counterpart in Post-processing does not either.
        QCOMPARE(Services::transcriptionKey(QStringLiteral("deepgram"), s, *m_secrets).source, Services::KeySource::None);
    }

    void configureCloudUsesTheSavedChoices()
    {
        Settings s;
        s.setProvider(QStringLiteral("openai"));
        s.setTranscriptionModel(QStringLiteral("openai"), QStringLiteral("whisper-1"));
        s.setHotwords(QStringLiteral("GETRAN, DETRAN"));
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("from-post")));
        QNetworkAccessManager nam;
        CloudProvider p(TranscriptionProfiles::get(QStringLiteral("groq")), &nam);
        Services::configureCloud(&p, Services::cloudProviderId(s), QString(), s, *m_secrets);
        QCOMPARE(p.id(), QStringLiteral("openai"));
        QCOMPARE(p.model(), QStringLiteral("whisper-1"));
        QCOMPARE(p.endpoint().toString(), QStringLiteral("https://api.openai.com/v1/audio/transcriptions"));
        QVERIFY(p.isConfigured()); // with the borrowed key
        // The model requested on the command line beats the saved one.
        Services::configureCloud(&p, QStringLiteral("openai"), QStringLiteral("gpt-transcribe"), s, *m_secrets);
        QCOMPARE(p.model(), QStringLiteral("gpt-transcribe"));
    }

    void vocabularyKeepsTheOldTextAndSplitsTerms()
    {
        Settings s;
        s.setHotwords(QStringLiteral("GETRAN, DETRAN\nRenave"));
        s.setCustomWords(QStringLiteral("Cepify\nDETRAN"));
        const Services::Vocabulary v = Services::vocabulary(s);
        // The text is what Groq and the custom server always received.
        QCOMPARE(v.text, QStringLiteral("GETRAN, DETRAN\nRenave, Cepify, DETRAN"));
        // The terms go one by one, without repetition.
        QCOMPARE(v.terms, (QStringList{QStringLiteral("GETRAN"), QStringLiteral("DETRAN"), QStringLiteral("Renave"),
                                       QStringLiteral("Cepify")}));
    }

    void unconfiguredExplainsWhatIsMissing()
    {
        Settings s;
        QNetworkAccessManager nam;
        QString problem;
        QVERIFY(!Services::makeTranscriber(QStringLiteral("openai"), QString(), s, *m_secrets, &nam, this, nullptr, &problem));
        QVERIFY2(problem.contains(QStringLiteral("key")), qPrintable(problem));
        QVERIFY(!Services::makeTranscriber(QStringLiteral("cepify"), QString(), s, *m_secrets, &nam, this, nullptr, &problem));
        QVERIFY2(problem.contains(QStringLiteral("address")), qPrintable(problem));
    }
};

QTEST_MAIN(CloudSetupTest)
#include "CloudSetupTest.moc"
