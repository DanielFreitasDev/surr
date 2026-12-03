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

// QVERIFY num auxiliar só sai do auxiliar (gotcha-qverify-em-funcao-auxiliar.md).
#define SURR_STEP(statement)                                                                                           \
    do {                                                                                                               \
        statement;                                                                                                     \
        if (QTest::currentTestFailed()) {                                                                              \
            return;                                                                                                    \
        }                                                                                                              \
    } while (false)

/**
 * O Atualizar procura de novo na hora do clique (escolha do Daniel na prova
 * humana da 0.9, 2026-12-03): instala a mais nova publicada naquele instante,
 * para se a versão avisada saiu do ar e, sem resposta, segue com a já
 * conferida. Releases assinadas de verdade no servidor falso, XDG temporário
 * e bandeja sem ícone. A preparação sempre para antes do supervisor (o .deb
 * da volta some do servidor): nenhum processo sobe.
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
        QSKIP(qPrintable(QStringLiteral("sem %1 nesta máquina").arg(missing)));
    }
    // Como no main: sem domínio, cada texto da bandeja avisa.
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
    // Configuração, marca e downloads num lugar só do teste.
    qputenv("XDG_CONFIG_HOME", m_xdg->filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", m_xdg->filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", m_xdg->filePath(QStringLiteral("cache")).toUtf8());
    m_http = std::make_unique<MockHttp>();
    SignedReleases::publish(*m_http, m_old, false);
    SignedReleases::publish(*m_http, m_new, true);
    m_settings = std::make_unique<Settings>();
    m_tray = std::make_unique<TrayIcon>(nullptr, false);
    m_manager = std::make_unique<UpdateManager>(m_settings.get(), m_tray.get(), &m_nam);
    // O "supervisor" do teste é o true: sai na hora, como um supervisor cuja
    // senha foi cancelada. O binário do teste nunca é chamado.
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
    // Sem o .deb da volta, a preparação para antes do supervisor.
    m_http->routes.remove("/releases/download/v0.9.0/surr_0.9.0-1_amd64.deb");
    m_http->requests.clear();
}

void UpdateManagerTest::installPicksTheNewestAtTheClick()
{
    SURR_STEP(becomeAvailable());
    // A 0.9.2 sai entre a última verificação e o clique.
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
    // A 0.9.1 sai do ar: a mais nova publicada volta a ser a instalada.
    SignedReleases::publish(*m_http, m_old, true);
    m_manager->install();
    QVERIFY(waitForState(QStringLiteral("up-to-date")));
    QVERIFY(status().value(QLatin1String("available")).toString().isEmpty());
    // Só a pergunta da mais nova: nada da volta nem de pacote.
    QCOMPARE(m_http->requests.size(), 1);
    QCOMPARE(m_http->requests.at(0).path, QByteArray("/releases/latest/download/surr-atualizacao.json"));
}

void UpdateManagerTest::installKeepsTheCheckedVersionWhenTheCheckFails()
{
    SURR_STEP(becomeAvailable());
    // A pergunta do clique falha: vale a 0.9.1 já conferida (assinada).
    m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{500, "{}"}};
    m_manager->install();
    QVERIFY(waitForState(QStringLiteral("failed")));
    QCOMPARE(status().value(QLatin1String("available")).toString(), QStringLiteral("0.9.1"));
    // A preparação seguiu com ela: buscou a release da volta.
    QVERIFY(requested("/releases/download/v0.9.0/surr-atualizacao.json"));
}

void UpdateManagerTest::aSupervisorThatEndsWithoutUpdatingOffersTheVersionAgain()
{
    // Senha cancelada, ajudante recusou, atualização adiada: o supervisor sai
    // e este daemon fica. A versão volta a ser oferecida, e o Atualizar e o
    // "Procurar agora" voltam a valer (até a prova humana da 0.9, o estado
    // ficava em "installing" até o próximo login).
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
    // E o "Procurar agora" volta a perguntar.
    m_http->requests.clear();
    m_manager->checkNow();
    QVERIFY(QTest::qWaitFor([this] { return requested("/releases/latest/download/surr-atualizacao.json"); }, 10'000));
}

QTEST_MAIN(UpdateManagerTest)
#include "UpdateManagerTest.moc"
