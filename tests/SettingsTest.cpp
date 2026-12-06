#include "PromptLibrary.h"
#include "Settings.h"

#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/**
 * The tests write real configuration, so QStandardPaths is redirected to a
 * temporary directory; otherwise the suite would overwrite the `surrrc` of
 * whoever ran it.
 */
class SettingsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        // The defaults must come from the code, not from leftovers of another
        // run: roundTripsValues writes values that wipe() does not undo (the
        // 0.4 Capsule/style key stayed "aurora" in the next run). This is the
        // test-mode surrrc (~/.qttest), never the user's.
        QFile::remove(surrrcPath());
    }

    void defaultsAreUsable();
    void roundTripsValues();
    void persistsAcrossInstances();
    void languageEmptyMeansAutomatic();
    void migratesPortugueseIdsOfAnExistingInstall();
    void freshInstallGetsNoForcedLanguage();

private:
    static QString surrrcPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/surrrc");
    }
    static QString readSurrrc()
    {
        QFile f(surrrcPath());
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }

    void wipe()
    {
        Settings s;
        s.setProvider(QStringLiteral("groq"));
        s.setLanguage(QStringLiteral("pt"));
        s.setGroqModel(QStringLiteral("whisper-large-v3-turbo"));
        s.setMinimumHoldMs(450);
        s.setAutoPaste(true);
        s.setCapsuleStyle(QStringLiteral("classic"));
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
    // A freshly installed app must be usable without the user opening the
    // settings: service, model and pasting already defined.
    QCOMPARE(s.provider(), QStringLiteral("groq"));
    QCOMPARE(s.groqModel(), QStringLiteral("whisper-large-v3-turbo"));
    QCOMPARE(s.preferredTrigger(), QStringLiteral("Pause"));
    QVERIFY(s.autoPaste());
    QCOMPARE(s.minimumHoldMs(), 450);
    QCOMPARE(s.pasteDelayMs(), 90);
    QVERIFY(!s.onboardingDone());
    // Audio must not stay on disk by default.
    QVERIFY(!s.debugKeepAudio());
    // The custom server has no default: the address is each user's.
    QVERIFY(s.cepifyBaseUrl().isEmpty());
    // The post-processing prompt is "Natural dictation" and it exists.
    QCOMPARE(s.postProcessPrompt(), QStringLiteral("dictation"));
    QVERIFY(PromptLibrary::builtin(s.postProcessPrompt()));
    // The capsule of someone who never opened the Capsule page is the one from
    // before 0.4: Classic, in the style's color, medium size, at the bottom.
    QCOMPARE(s.capsuleStyle(), QStringLiteral("classic"));
    QVERIFY(s.capsuleColor().isEmpty());
    QCOMPARE(s.capsuleSize(), QStringLiteral("medium"));
    QCOMPARE(s.capsulePosition(), QStringLiteral("bottom"));
    // The capsule theme (0.6) follows Plasma's: on dark, the usual one.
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
    // Empty is meaningful: the `language` parameter is omitted from the
    // request and the model detects it by itself. It must not silently turn
    // into a default value.
    QVERIFY(s.language().isEmpty());
    wipe();
}

// 0.10 moved the stored ids to English. An existing surrrc is rewritten once
// and keeps dictating in Portuguese.
void SettingsTest::migratesPortugueseIdsOfAnExistingInstall()
{
    QFile::remove(surrrcPath());
    {
        QFile f(surrrcPath());
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Capsule]\nstyle=ilha\n\n"
                "[PostProcess]\nprompt=ditado\n\n"
                "[Prompt.ditado]\ntext=my edited prompt\n");
    }
    {
        Settings s;
        QCOMPARE(s.capsuleStyle(), QStringLiteral("island"));
        QCOMPARE(s.postProcessPrompt(), QStringLiteral("dictation"));
        // "pt" was the implicit default, so it is written down for old installs.
        QCOMPARE(s.language(), QStringLiteral("pt"));
    }
    // The file itself was rewritten, not just read through the aliases.
    const QString text = readSurrrc();
    QVERIFY2(text.contains(QStringLiteral("style=island")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("ilha")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("prompt=dictation")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("[Prompt.dictation]")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("text=my edited prompt")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("[Prompt.ditado]")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("language=pt")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("configVersion=10")), qPrintable(text));
    QFile::remove(surrrcPath());
}

// A new install is marked as migrated and no language is forced on it: it
// follows the desktop's.
void SettingsTest::freshInstallGetsNoForcedLanguage()
{
    QFile::remove(surrrcPath());
    // A Plasma desktop ships a kdeglobals in XDG_CONFIG_DIRS, and KConfig merges
    // it into every config: the migration must still see a new install. One is
    // planted here, so the test does not depend on the machine.
    QTemporaryDir configDirs;
    QVERIFY(configDirs.isValid());
    QFile globals(configDirs.path() + QStringLiteral("/kdeglobals"));
    QVERIFY(globals.open(QIODevice::WriteOnly));
    globals.write("[General]\nColorScheme=BreezeDark\n[KDE]\nLookAndFeelPackage=org.kde.breezedark.desktop\n");
    globals.close();
    const QByteArray savedDirs = qgetenv("XDG_CONFIG_DIRS");
    qputenv("XDG_CONFIG_DIRS", QFile::encodeName(configDirs.path()));
    {
        Settings s;
        Q_UNUSED(s);
    }
    if (savedDirs.isNull()) {
        qunsetenv("XDG_CONFIG_DIRS");
    } else {
        qputenv("XDG_CONFIG_DIRS", savedDirs);
    }
    const QString text = readSurrrc();
    QVERIFY2(text.contains(QStringLiteral("configVersion=10")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("language=")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("[Transcription]")), qPrintable(text));
    QFile::remove(surrrcPath());
}

QTEST_MAIN(SettingsTest)
#include "SettingsTest.moc"
