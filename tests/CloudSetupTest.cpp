// Configuração da nuvem (0.8): o modelo e o endereço de cada provedor, o
// contrato da 0.1.0 (groqModel e cepifyBaseUrl seguem valendo) e a chave
// emprestada entre Transcrição e Pós-processamento. Roda com o refúgio em
// arquivo num XDG temporário: nunca toca no KWallet nem no surrrc do usuário.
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

    /// Começa cada caso sem configuração nem chave nenhuma. Cada caso cria o
    /// seu Settings: o anterior já gravou e foi destruído.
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
        // Quem já tinha chave da Groq ou do servidor próprio não perde nada.
        QCOMPARE(SecretStore::transcriptionKeyName(QStringLiteral("groq")), QStringLiteral("groq.apiKey"));
        QCOMPARE(SecretStore::transcriptionKeyName(QStringLiteral("cepify")), QStringLiteral("cepify.apiKey"));
        QCOMPARE(SecretStore::transcriptionKeyName(QStringLiteral("openai")), QStringLiteral("stt.openai.apiKey"));
        QVERIFY(SecretStore::transcriptionKeyName(QStringLiteral("openai")) != SecretStore::llmKeyName(QStringLiteral("openai")));
    }

    void oldKeysKeepTheirMeaning()
    {
        Settings s;
        // Contrato da 0.1.0: os padrões continuam os mesmos.
        QCOMPARE(s.provider(), QStringLiteral("groq"));
        QCOMPARE(s.transcriptionModel(QStringLiteral("groq")), QStringLiteral("whisper-large-v3-turbo"));
        s.setTranscriptionModel(QStringLiteral("groq"), QStringLiteral("whisper-large-v3"));
        QCOMPARE(s.groqModel(), QStringLiteral("whisper-large-v3"));
        s.setTranscriptionBaseUrl(QStringLiteral("cepify"), QStringLiteral("https://whisper.exemplo.com.br"));
        QCOMPARE(s.cepifyBaseUrl(), QStringLiteral("https://whisper.exemplo.com.br"));
        // Os novos guardam no grupo de cada um, com o padrão do catálogo.
        QCOMPARE(s.transcriptionModel(QStringLiteral("openai")), QStringLiteral("gpt-transcribe"));
        s.setTranscriptionModel(QStringLiteral("openai"), QStringLiteral("whisper-1"));
        QCOMPARE(s.transcriptionModel(QStringLiteral("openai")), QStringLiteral("whisper-1"));
        QCOMPARE(s.transcriptionModel(QStringLiteral("custom")), QString());
    }

    void cloudProviderComesBackAfterLocal()
    {
        Settings s;
        // Quem veio da 0.7 no servidor próprio volta a ele ao sair do Local.
        s.setProvider(QStringLiteral("cepify"));
        QCOMPARE(s.cloudProvider(), QStringLiteral("cepify"));
        s.setProvider(QStringLiteral("local"));
        s.setCloudProvider(QStringLiteral("openai"));
        QCOMPARE(s.cloudProvider(), QStringLiteral("openai"));
        // Id fora do catálogo cai na Groq, como sempre caiu.
        s.setCloudProvider(QStringLiteral("provedor-do-futuro"));
        QCOMPARE(Services::cloudProviderId(s), QStringLiteral("groq"));
    }

    void localKeepsTheCloudProviderOnDisk()
    {
        // Achado da revisão da 0.8: quem vinha da 0.7 no servidor próprio,
        // sem `cloudProvider` gravado, passava pelo Local e voltava na Groq.
        {
            // O surrrc como a 0.7 deixava: provider, sem cloudProvider.
            QDir().mkpath(m_dir.filePath(QStringLiteral("config")));
            QFile f(m_dir.filePath(QStringLiteral("config/surrrc")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Transcription]\nprovider=cepify\n");
        }
        {
            Settings s;
            s.setProvider(QStringLiteral("local")); // só isto: a janela não grava cloudProvider
            s.save();
        }
        Settings reread;
        QCOMPARE(reread.provider(), QStringLiteral("local"));
        QCOMPARE(reread.cloudProvider(), QStringLiteral("cepify"));
        // Local de novo não apaga a lembrança.
        reread.setProvider(QStringLiteral("local"));
        QCOMPARE(reread.cloudProvider(), QStringLiteral("cepify"));
    }

    void ownKeyWins()
    {
        Settings s;
        QVERIFY(m_secrets->write(SecretStore::transcriptionKeyName(QStringLiteral("openai")), QStringLiteral("propria")));
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("do-pos")));
        const Services::ProviderKey k = Services::transcriptionKey(QStringLiteral("openai"), s, *m_secrets);
        QCOMPARE(k.key, QStringLiteral("propria"));
        QCOMPARE(k.source, Services::KeySource::Own);
    }

    void borrowsFromPostProcessOnTheOfficialAddress()
    {
        Settings s;
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("do-pos")));
        Services::ProviderKey k = Services::transcriptionKey(QStringLiteral("openai"), s, *m_secrets);
        QCOMPARE(k.key, QStringLiteral("do-pos"));
        QCOMPARE(k.source, Services::KeySource::Borrowed);

        // Com o endereço trocado no Pós-processamento, a chave de lá foi feita
        // para outro host: não vem.
        s.setPostProcessBaseUrl(QStringLiteral("openai"), QStringLiteral("https://proxy.exemplo.com.br/v1"));
        k = Services::transcriptionKey(QStringLiteral("openai"), s, *m_secrets);
        QVERIFY(k.key.isEmpty());
        QCOMPARE(k.source, Services::KeySource::None);
    }

    void postProcessBorrowsFromTranscription()
    {
        Settings s;
        QVERIFY(m_secrets->write(SecretStore::transcriptionKeyName(QStringLiteral("openrouter")), QStringLiteral("da-transcricao")));
        QCOMPARE(Services::transcriptionKeyForLlm(QStringLiteral("openrouter"), s, *m_secrets), QStringLiteral("da-transcricao"));
        // A Groq, como desde a 0.2, pela chave de sempre.
        QVERIFY(m_secrets->write(SecretStore::transcriptionKeyName(QStringLiteral("groq")), QStringLiteral("gsk-teste")));
        QCOMPARE(Services::transcriptionKeyForLlm(QStringLiteral("groq"), s, *m_secrets), QStringLiteral("gsk-teste"));
        // Endereço trocado no Pós-processamento: nada.
        s.setPostProcessBaseUrl(QStringLiteral("openrouter"), QStringLiteral("https://outro.exemplo.com.br/v1"));
        QVERIFY(Services::transcriptionKeyForLlm(QStringLiteral("openrouter"), s, *m_secrets).isEmpty());
        // Provedor do pós sem par na transcrição: nada.
        QVERIFY(Services::transcriptionKeyForLlm(QStringLiteral("anthropic"), s, *m_secrets).isEmpty());
    }

    void borrowedKeyNeverComesBack()
    {
        Settings s;
        // Só a do Pós existe: a Transcrição empresta, e o Pós não "pega de
        // volta" uma emprestada (ele já tem a dele).
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("do-pos")));
        QVERIFY(Services::transcriptionKeyForLlm(QStringLiteral("openai"), s, *m_secrets).isEmpty());
    }

    void customServersNeverBorrow()
    {
        Settings s;
        for (const QString &llm : {QStringLiteral("openai"), QStringLiteral("groq"), QStringLiteral("custom-openai")}) {
            QVERIFY(m_secrets->write(SecretStore::llmKeyName(llm), QStringLiteral("do-pos")));
        }
        QCOMPARE(Services::transcriptionKey(QStringLiteral("custom"), s, *m_secrets).source, Services::KeySource::None);
        QCOMPARE(Services::transcriptionKey(QStringLiteral("cepify"), s, *m_secrets).source, Services::KeySource::None);
        // Provedor sem par no Pós-processamento também não.
        QCOMPARE(Services::transcriptionKey(QStringLiteral("deepgram"), s, *m_secrets).source, Services::KeySource::None);
    }

    void configureCloudUsesTheSavedChoices()
    {
        Settings s;
        s.setProvider(QStringLiteral("openai"));
        s.setTranscriptionModel(QStringLiteral("openai"), QStringLiteral("whisper-1"));
        s.setHotwords(QStringLiteral("GETRAN, DETRAN"));
        QVERIFY(m_secrets->write(SecretStore::llmKeyName(QStringLiteral("openai")), QStringLiteral("do-pos")));
        QNetworkAccessManager nam;
        CloudProvider p(TranscriptionProfiles::get(QStringLiteral("groq")), &nam);
        Services::configureCloud(&p, Services::cloudProviderId(s), QString(), s, *m_secrets);
        QCOMPARE(p.id(), QStringLiteral("openai"));
        QCOMPARE(p.model(), QStringLiteral("whisper-1"));
        QCOMPARE(p.endpoint().toString(), QStringLiteral("https://api.openai.com/v1/audio/transcriptions"));
        QVERIFY(p.isConfigured()); // com a chave emprestada
        // O modelo pedido na linha de comando vence o gravado.
        Services::configureCloud(&p, QStringLiteral("openai"), QStringLiteral("gpt-transcribe"), s, *m_secrets);
        QCOMPARE(p.model(), QStringLiteral("gpt-transcribe"));
    }

    void vocabularyKeepsTheOldTextAndSplitsTerms()
    {
        Settings s;
        s.setHotwords(QStringLiteral("GETRAN, DETRAN\nRenave"));
        s.setCustomWords(QStringLiteral("Cepify\nDETRAN"));
        const Services::Vocabulary v = Services::vocabulary(s);
        // O texto é o que a Groq e o servidor próprio sempre receberam.
        QCOMPARE(v.text, QStringLiteral("GETRAN, DETRAN\nRenave, Cepify, DETRAN"));
        // Os termos vão um a um, sem repetição.
        QCOMPARE(v.terms, (QStringList{QStringLiteral("GETRAN"), QStringLiteral("DETRAN"), QStringLiteral("Renave"),
                                       QStringLiteral("Cepify")}));
    }

    void unconfiguredExplainsWhatIsMissing()
    {
        Settings s;
        QNetworkAccessManager nam;
        QString problem;
        QVERIFY(!Services::makeTranscriber(QStringLiteral("openai"), QString(), s, *m_secrets, &nam, this, nullptr, &problem));
        QVERIFY2(problem.contains(QStringLiteral("chave")), qPrintable(problem));
        QVERIFY(!Services::makeTranscriber(QStringLiteral("cepify"), QString(), s, *m_secrets, &nam, this, nullptr, &problem));
        QVERIFY2(problem.contains(QStringLiteral("endereço")), qPrintable(problem));
    }
};

QTEST_MAIN(CloudSetupTest)
#include "CloudSetupTest.moc"
