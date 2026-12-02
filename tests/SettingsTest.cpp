#include "PromptLibrary.h"
#include "Settings.h"

#include <QFile>
#include <QStandardPaths>
#include <QTest>

using namespace surr;

/**
 * Os testes escrevem configuração de verdade, então o QStandardPaths é
 * redirecionado para um diretório temporário — do contrário a suíte
 * sobrescreveria o `surrrc` do usuário que a rodou.
 */
class SettingsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        // Os padrões têm de vir do código, não de sobra de outra rodada: o
        // roundTripsValues grava valores que o wipe() não desfaz (a chave
        // Capsule/style da 0.4 ficava "aurora" na rodada seguinte). É o
        // surrrc do modo de teste (~/.qttest), nunca o do usuário.
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                      + QStringLiteral("/surrrc"));
    }

    void defaultsAreUsable();
    void roundTripsValues();
    void persistsAcrossInstances();
    void languageEmptyMeansAutomatic();

private:
    void wipe()
    {
        Settings s;
        s.setProvider(QStringLiteral("groq"));
        s.setLanguage(QStringLiteral("pt"));
        s.setGroqModel(QStringLiteral("whisper-large-v3-turbo"));
        s.setMinimumHoldMs(450);
        s.setAutoPaste(true);
        s.setCapsuleStyle(QStringLiteral("classica"));
        s.setCapsuleColor(QString());
        s.setCapsuleSize(QStringLiteral("medium"));
        s.setCapsulePosition(QStringLiteral("bottom"));
        s.setCapsuleTheme(QStringLiteral("auto"));
        s.save();
    }
};

void SettingsTest::defaultsAreUsable()
{
    Settings s;
    // Um aplicativo recém-instalado precisa estar utilizável sem o usuário
    // abrir as configurações: serviço, modelo, idioma e colagem já definidos.
    QCOMPARE(s.provider(), QStringLiteral("groq"));
    QCOMPARE(s.groqModel(), QStringLiteral("whisper-large-v3-turbo"));
    QCOMPARE(s.preferredTrigger(), QStringLiteral("Pause"));
    QVERIFY(s.autoPaste());
    QCOMPARE(s.minimumHoldMs(), 450);
    QCOMPARE(s.pasteDelayMs(), 90);
    QVERIFY(!s.onboardingDone());
    // O áudio não deve ficar em disco por padrão.
    QVERIFY(!s.debugKeepAudio());
    // O servidor próprio não tem padrão: o endereço é de cada usuário.
    QVERIFY(s.cepifyBaseUrl().isEmpty());
    // O prompt do pós-processamento é o "Ditado natural" e ele existe.
    QCOMPARE(s.postProcessPrompt(), QStringLiteral("ditado"));
    QVERIFY(PromptLibrary::builtin(s.postProcessPrompt()));
    // A cápsula de quem nunca abriu a página Cápsula é a de antes da 0.4:
    // Clássica, na cor do estilo, tamanho médio, embaixo.
    QCOMPARE(s.capsuleStyle(), QStringLiteral("classica"));
    QVERIFY(s.capsuleColor().isEmpty());
    QCOMPARE(s.capsuleSize(), QStringLiteral("medium"));
    QCOMPARE(s.capsulePosition(), QStringLiteral("bottom"));
    // O tema da cápsula (0.6) segue o do Plasma: no escuro, a de sempre.
    QCOMPARE(s.capsuleTheme(), QStringLiteral("auto"));
}

void SettingsTest::roundTripsValues()
{
    Settings s;
    s.setProvider(QStringLiteral("cepify"));
    s.setGroqModel(QStringLiteral("whisper-large-v3"));
    s.setLanguage(QStringLiteral("en"));
    s.setMinimumHoldMs(600);
    s.setAutoPaste(false);
    s.setTerminalPasteMode(true);
    s.setHotwords(QStringLiteral("Cepify, Fortaleza"));
    s.setCapsuleStyle(QStringLiteral("aurora"));
    s.setCapsuleColor(QStringLiteral("#1fd1c1"));
    s.setCapsuleSize(QStringLiteral("large"));
    s.setCapsulePosition(QStringLiteral("top"));
    s.setCapsuleTheme(QStringLiteral("light"));

    QCOMPARE(s.provider(), QStringLiteral("cepify"));
    QCOMPARE(s.groqModel(), QStringLiteral("whisper-large-v3"));
    QCOMPARE(s.language(), QStringLiteral("en"));
    QCOMPARE(s.minimumHoldMs(), 600);
    QVERIFY(!s.autoPaste());
    QVERIFY(s.terminalPasteMode());
    QCOMPARE(s.hotwords(), QStringLiteral("Cepify, Fortaleza"));
    QCOMPARE(s.capsuleStyle(), QStringLiteral("aurora"));
    QCOMPARE(s.capsuleColor(), QStringLiteral("#1fd1c1"));
    QCOMPARE(s.capsuleSize(), QStringLiteral("large"));
    QCOMPARE(s.capsulePosition(), QStringLiteral("top"));
    QCOMPARE(s.capsuleTheme(), QStringLiteral("light"));
    wipe();
}

void SettingsTest::persistsAcrossInstances()
{
    {
        Settings s;
        s.setLanguage(QStringLiteral("es"));
        s.setMinimumHoldMs(321);
        s.save();
    }
    {
        Settings s;
        QCOMPARE(s.language(), QStringLiteral("es"));
        QCOMPARE(s.minimumHoldMs(), 321);
    }
    wipe();
}

void SettingsTest::languageEmptyMeansAutomatic()
{
    Settings s;
    s.setLanguage(QString());
    // Vazio é significativo: o parâmetro `language` é omitido da requisição,
    // e o modelo detecta sozinho. Não pode virar um valor padrão silencioso.
    QVERIFY(s.language().isEmpty());
    wipe();
}

QTEST_MAIN(SettingsTest)
#include "SettingsTest.moc"
