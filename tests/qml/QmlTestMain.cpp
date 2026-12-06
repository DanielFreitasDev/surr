// The QML test runner of the project: Qt's qmltestrunner plus KI18n.
//
// The components call KI18n.i18n() for their texts, which only resolves in an
// engine set up by KLocalization::setupLocalizedContext(). Qt's stock
// qmltestrunner cannot do that, so the QML tests, the capsule lab and the
// design tools run through this binary instead:
//
//   build-dev/bin/surr-qmltest -input tests/qml
//
// The language follows LANGUAGE (the test suite sets "en"), and the catalogs are
// the ones built next to this binary (<build>/share/locale).
#include "InterfaceLanguage.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>

#include <QQmlEngine>
#include <QtQuickTest>

class Setup : public QObject
{
    Q_OBJECT
public Q_SLOTS:
    void applicationAvailable()
    {
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
        surr::InterfaceLanguage::registerCatalogs();
    }
    void qmlEngineAvailable(QQmlEngine *engine) { KLocalization::setupLocalizedContext(engine); }
};

QUICK_TEST_MAIN_WITH_SETUP(surr_qmltest, Setup)

#include "QmlTestMain.moc"
