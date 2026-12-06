// The interface language (0.10): the codes the settings page offers, the
// gettext list each one becomes, and a switch at runtime reaching both C++
// i18n() and a QML binding that uses KI18n.i18n(), against the catalogs built
// next to the test binary (<build>/share/locale).
#include "InterfaceLanguage.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>

#include <QCoreApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

#include <clocale>

using namespace surr;

class InterfaceLanguageTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
        InterfaceLanguage::registerCatalogs();
    }

    void cleanup()
    {
        InterfaceLanguage::apply(QStringLiteral("en_US"));
        QCoreApplication::processEvents();
    }

    void normalizesUnknownCodesToSystem()
    {
        QCOMPARE(InterfaceLanguage::normalized(QStringLiteral("pt_BR")), QStringLiteral("pt_BR"));
        QCOMPARE(InterfaceLanguage::normalized(QStringLiteral("es")), QStringLiteral("es"));
        QCOMPARE(InterfaceLanguage::normalized(QStringLiteral("en_US")), QStringLiteral("en_US"));
        QCOMPARE(InterfaceLanguage::normalized(QStringLiteral("fr")), QStringLiteral("system"));
        QCOMPARE(InterfaceLanguage::normalized(QString()), QStringLiteral("system"));
    }

    void systemLeavesTheChoiceToTheEnvironment()
    {
        QVERIFY(InterfaceLanguage::gettextLanguages(QStringLiteral("system")).isEmpty());
        QCOMPARE(InterfaceLanguage::gettextLanguages(QStringLiteral("es")), QStringList{QStringLiteral("es")});
    }

    void switchesCppStringsAtRuntime()
    {
        InterfaceLanguage::apply(QStringLiteral("pt_BR"));
        if (!InterfaceLanguage::canTranslate()) {
            QSKIP("C/POSIX locale and no UTF-8 locale installed: gettext cannot translate here");
        }
        QCOMPARE(i18n("Quit"), QStringLiteral("Sair"));
        InterfaceLanguage::apply(QStringLiteral("es"));
        QCOMPARE(i18n("Quit"), QStringLiteral("Salir"));
        InterfaceLanguage::apply(QStringLiteral("en_US"));
        QCOMPARE(i18n("Quit"), QStringLiteral("Quit"));
    }

    // A system in the C locale still gets the chosen language, as long as
    // any UTF-8 locale is installed (debhelper runs the suite with
    // LC_ALL=C.UTF-8; this is what failed in the 0.10.0 package build).
    void translatesUnderTheCLocale()
    {
        const QByteArray saved = std::setlocale(LC_MESSAGES, nullptr);
        std::setlocale(LC_MESSAGES, "C.UTF-8");
        InterfaceLanguage::apply(QStringLiteral("en_US"));
        InterfaceLanguage::apply(QStringLiteral("pt_BR"));
        const bool can = InterfaceLanguage::canTranslate();
        const QString quit = i18n("Quit");
        std::setlocale(LC_MESSAGES, saved.constData());
        if (!can) {
            QSKIP("no UTF-8 locale installed besides C.UTF-8");
        }
        QCOMPARE(quit, QStringLiteral("Sair"));
    }

    void reportsWhetherTheLanguageChanged()
    {
        InterfaceLanguage::apply(QStringLiteral("es"));
        QVERIFY(!InterfaceLanguage::apply(QStringLiteral("es")));
        QVERIFY(InterfaceLanguage::apply(QStringLiteral("pt_BR")));
    }

    void reevaluatesQmlBindings()
    {
        QQmlEngine engine;
        KLocalization::setupLocalizedContext(&engine);
        QQmlComponent component(&engine);
        component.setData(QByteArrayLiteral("import QtQuick\nimport org.kde.ki18n\n"
                                            "QtObject { property string label: KI18n.i18n(\"Quit\") }"),
                          QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        QCOMPARE(object->property("label").toString(), QStringLiteral("Quit"));

        InterfaceLanguage::apply(QStringLiteral("pt_BR"));
        if (!InterfaceLanguage::canTranslate()) {
            QSKIP("C/POSIX locale and no UTF-8 locale installed: gettext cannot translate here");
        }
        QTRY_COMPARE(object->property("label").toString(), QStringLiteral("Sair"));
        InterfaceLanguage::apply(QStringLiteral("es"));
        QTRY_COMPARE(object->property("label").toString(), QStringLiteral("Salir"));
    }
};

QTEST_GUILESS_MAIN(InterfaceLanguageTest)

#include "InterfaceLanguageTest.moc"
