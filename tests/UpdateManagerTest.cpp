#include "MockHttp.h"
#include "Settings.h"
#include "SignedReleases.h"
#include "TrayIcon.h"
#include "UpdateManager.h"

#include <KLocalizedString>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <memory>

using namespace surr;

// A QVERIFY in a helper only leaves the helper (gotcha-qverify-in-helper-function.md).
#define SURR_STEP(statement)                                                                                           \
    do {                                                                                                               \
        statement;                                                                                                     \
        if (QTest::currentTestFailed()) {                                                                              \
            return;                                                                                                    \
        }                                                                                                              \
    } while (false)

/**
 * Update checks again at the moment of the click (Daniel's choice in the 0.9
 * human proof, 2026-12-03): it installs the newest published at that instant,
 * stops if the announced version was taken down and, with no answer, goes on
 * with the one already checked. Really signed releases on the fake server,
 * temporary XDG and a tray without an icon. The preparation always stops
 * before the supervisor (the rollback .deb disappears from the server): no
 * process starts.
 */
class UpdateManagerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void installPicksTheNewestAtTheClick();
    void installStopsWhenTheVersionIsGone();
    void installKeepsTheCheckedVersionWhenTheCheckFails();
    void aSupervisorThatEndsWithoutUpdatingOffersTheVersionAgain();

private:
    QJsonObject status() const { return QJsonDocument::fromJson(m_manager->statusJson().toUtf8()).object(); }
    bool waitForState(const QString &state);
    bool requested(const QByteArray &path) const;
    void becomeAvailable();

    SignedReleases m_signed;
    Release m_old;
    Release m_new;
    Release m_newer;
    QNetworkAccessManager m_nam;
    std::unique_ptr<QTemporaryDir> m_xdg;
    std::unique_ptr<MockHttp> m_http;
    std::unique_ptr<Settings> m_settings;
    std::unique_ptr<TrayIcon> m_tray;
    std::unique_ptr<UpdateManager> m_manager;
};

void UpdateManagerTest::initTestCase()
{
    if (const QString missing = SignedReleases::missingTools(); !missing.isEmpty()) {
        QSKIP(qPrintable(QStringLiteral("no %1 on this machine").arg(missing)));
    }
    // As in main: without a domain, every tray text warns.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    QVERIFY(m_signed.setUp());
    m_old = m_signed.make(QStringLiteral("0.9.0-1"));
    m_new = m_signed.make(QStringLiteral("0.9.1-1"));
    m_newer = m_signed.make(QStringLiteral("0.9.2-1"));
    QVERIFY(!m_old.deb.isEmpty() && !m_new.signature.isEmpty() && !m_newer.signature.isEmpty());
}

void UpdateManagerTest::cleanupTestCase() { m_signed.tearDown(); }

void UpdateManagerTest::init()
{
    m_xdg = std::make_unique<QTemporaryDir>();
    QVERIFY(m_xdg->isValid());
    // Configuration, marker and downloads in a place of the test's own.
    qputenv("XDG_CONFIG_HOME", m_xdg->filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", m_xdg->filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", m_xdg->filePath(QStringLiteral("cache")).toUtf8());
    m_http = std::make_unique<MockHttp>();
    SignedReleases::publish(*m_http, m_old, false);
    SignedReleases::publish(*m_http, m_new, true);
    m_settings = std::make_unique<Settings>();
    m_tray = std::make_unique<TrayIcon>(nullptr, false);
    m_manager = std::make_unique<UpdateManager>(m_settings.get(), m_tray.get(), &m_nam);
    // The test's "supervisor" is `true`: it exits at once, like a supervisor
    // whose password was canceled. The test binary is never called.
    m_manager->startForTest(m_signed.source(*m_http), QStringLiteral("0.9.0-1"),
                            QStandardPaths::findExecutable(QStringLiteral("true")));
}

void UpdateManagerTest::cleanup()
{
    m_manager.reset();
    m_tray.reset();
    m_settings.reset();
    m_http.reset();
    m_xdg.reset();
}

bool UpdateManagerTest::waitForState(const QString &state)
{
    return QTest::qWaitFor([this, &state] { return status().value(QLatin1String("state")).toString() == state; }, 20'000);
}

bool UpdateManagerTest::requested(const QByteArray &path) const
{
    return std::any_of(m_http->requests.cbegin(), m_http->requests.cend(),
                       [&path](const MockHttp::Request &r) { return r.path == path; });
}

void UpdateManagerTest::becomeAvailable()
{
    m_manager->checkNow();
    QVERIFY(waitForState(QStringLiteral("available")));
    QCOMPARE(status().value(QLatin1String("available")).toString(), QStringLiteral("0.9.1"));
    // Without the rollback .deb, the preparation stops before the supervisor.
    m_http->routes.remove("/releases/download/v0.9.0/surr_0.9.0-1_amd64.deb");
    m_http->requests.clear();
}

void UpdateManagerTest::installPicksTheNewestAtTheClick()
{
    SURR_STEP(becomeAvailable());
    // 0.9.2 comes out between the last check and the click.
    SignedReleases::publish(*m_http, m_newer, true);
    m_manager->install();
    QVERIFY(waitForState(QStringLiteral("failed")));
    QCOMPARE(status().value(QLatin1String("available")).toString(), QStringLiteral("0.9.2"));
    QVERIFY(requested("/releases/latest/download/surr-atualizacao.json"));
    QVERIFY(requested("/releases/download/v0.9.2/surr-atualizacao.json.sig"));
}

void UpdateManagerTest::installStopsWhenTheVersionIsGone()
{
    SURR_STEP(becomeAvailable());
    // 0.9.1 is taken down: the newest published is the installed one again.
    SignedReleases::publish(*m_http, m_old, true);
    m_manager->install();
    QVERIFY(waitForState(QStringLiteral("up-to-date")));
    QVERIFY(status().value(QLatin1String("available")).toString().isEmpty());
    // Only the question about the newest: nothing about the rollback or a package.
    QCOMPARE(m_http->requests.size(), 1);
    QCOMPARE(m_http->requests.at(0).path, QByteArray("/releases/latest/download/surr-atualizacao.json"));
}

void UpdateManagerTest::installKeepsTheCheckedVersionWhenTheCheckFails()
{
    SURR_STEP(becomeAvailable());
    // The click's question fails: the already checked 0.9.1 (signed) stands.
    m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{500, "{}"}};
    m_manager->install();
    QVERIFY(waitForState(QStringLiteral("failed")));
    QCOMPARE(status().value(QLatin1String("available")).toString(), QStringLiteral("0.9.1"));
    // The preparation went on with it: it fetched the rollback release.
    QVERIFY(requested("/releases/download/v0.9.0/surr-atualizacao.json"));
}

void UpdateManagerTest::aSupervisorThatEndsWithoutUpdatingOffersTheVersionAgain()
{
    // Password canceled, helper refused, update postponed: the supervisor exits
    // and this daemon stays. The version is offered again, and Update and
    // "Check now" work again (until the 0.9 human proof, the state stayed on
    // "installing" until the next login).
    m_manager->checkNow();
    QVERIFY(waitForState(QStringLiteral("available")));
    QStringList states;
    connect(m_manager.get(), &UpdateManager::statusChanged, this, [&states](const QString &json) {
        states << QJsonDocument::fromJson(json.toUtf8()).object().value(QLatin1String("state")).toString();
    });
    m_manager->install();
    QVERIFY2(QTest::qWaitFor([&states] { return states.contains(QStringLiteral("installing"))
                                                && states.last() == QStringLiteral("available"); },
                             20'000),
             qPrintable(states.join(QLatin1Char(' '))));
    QCOMPARE(status().value(QLatin1String("available")).toString(), QStringLiteral("0.9.1"));
    // And "Check now" asks again.
    m_http->requests.clear();
    m_manager->checkNow();
    QVERIFY(QTest::qWaitFor([this] { return requested("/releases/latest/download/surr-atualizacao.json"); }, 10'000));
}

QTEST_MAIN(UpdateManagerTest)
#include "UpdateManagerTest.moc"
