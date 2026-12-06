#include "PortalPaths.h"

#include <QRegularExpression>
#include <QTest>

using namespace surr;

class PortalPathsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sanitizesBusName_data();
    void sanitizesBusName();
    void buildsRequestPath();
    void tokensAreValidPathElements();
};

void PortalPathsTest::sanitizesBusName_data()
{
    QTest::addColumn<QString>("bus");
    QTest::addColumn<QString>("expected");

    // ":1.234" -> "1_234": drops the leading ':' and turns '.' into '_'.
    QTest::newRow("typical") << QStringLiteral(":1.234") << QStringLiteral("1_234");
    QTest::newRow("without colon") << QStringLiteral("1.234") << QStringLiteral("1_234");
    QTest::newRow("several dots") << QStringLiteral(":1.2.3") << QStringLiteral("1_2_3");
}

void PortalPathsTest::sanitizesBusName()
{
    QFETCH(QString, bus);
    QFETCH(QString, expected);
    QCOMPARE(PortalPaths::sanitizeBusName(bus), expected);
}

void PortalPathsTest::buildsRequestPath()
{
    // Predicting this path is what allows connecting to Response BEFORE the
    // call. Getting it wrong freezes the application waiting for a signal that
    // has already passed.
    QCOMPARE(PortalPaths::requestPath(QStringLiteral(":1.42"), QStringLiteral("tok1")),
             QStringLiteral("/org/freedesktop/portal/desktop/request/1_42/tok1"));
}

void PortalPathsTest::tokensAreValidPathElements()
{
    static const QRegularExpression valid(QStringLiteral("^[A-Za-z0-9_]+$"));
    QSet<QString> seen;
    for (int i = 0; i < 200; ++i) {
        const QString token = PortalPaths::makeToken("req");
        QVERIFY2(valid.match(token).hasMatch(), qPrintable(token));
        seen.insert(token);
    }
    // Repeated tokens would make two simultaneous calls listen on the same
    // Request path, and one would consume the other's response.
    QCOMPARE(seen.size(), 200);
}

QTEST_MAIN(PortalPathsTest)
#include "PortalPathsTest.moc"
