#include "TextReplacer.h"

#include <QTest>

using namespace surr;

class TextReplacerTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void replacesEveryVariant_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("expected");
        // As grafias que o Whisper devolveu de verdade para "GETRAN".
        QTest::newRow("G-Tran") << QStringLiteral("o G-Tran caiu") << QStringLiteral("o GETRAN caiu");
        QTest::newRow("gtran") << QStringLiteral("no gtran.") << QStringLiteral("no GETRAN.");
        QTest::newRow("GTRAN") << QStringLiteral("GTRAN") << QStringLiteral("GETRAN");
        QTest::newRow("G-TRAN") << QStringLiteral("(G-TRAN)") << QStringLiteral("(GETRAN)");
        QTest::newRow("Getran") << QStringLiteral("Getran, ok") << QStringLiteral("GETRAN, ok");
        QTest::newRow("duas") << QStringLiteral("gtran e G-Tran") << QStringLiteral("GETRAN e GETRAN");
        QTest::newRow("acentuado ao lado") << QStringLiteral("éGTRAN") << QStringLiteral("éGTRAN");
    }
    void replacesEveryVariant()
    {
        QFETCH(QString, input);
        QFETCH(QString, expected);
        const TextReplacer r(QStringLiteral("G-Tran, gtran, GTRAN, G-TRAN, Getran = GETRAN"));
        QCOMPARE(r.apply(input), expected);
    }

    void leavesLongerWordsAlone()
    {
        const TextReplacer r(QStringLiteral("gtran = GETRAN"));
        QCOMPARE(r.apply(QStringLiteral("gtransporte gtran_x")), QStringLiteral("gtransporte gtran_x"));
    }

    void ignoresMalformedLines()
    {
        const TextReplacer r(QStringLiteral("sem igual\n= sem variante\nx =\n\n  a , b = C  "));
        QCOMPARE(r.apply(QStringLiteral("a b x")), QStringLiteral("C C x"));
    }

    void escapesRegexCharacters()
    {
        const TextReplacer r(QStringLiteral("c++, a.b = CPP"));
        QCOMPARE(r.apply(QStringLiteral("c++ e a.b e axb")), QStringLiteral("CPP e CPP e axb"));
    }

    void emptyRulesKeepText()
    {
        const TextReplacer r{QString()};
        QVERIFY(r.isEmpty());
        QCOMPARE(r.apply(QStringLiteral("Getran")), QStringLiteral("Getran"));
    }
};

QTEST_GUILESS_MAIN(TextReplacerTest)
#include "TextReplacerTest.moc"
