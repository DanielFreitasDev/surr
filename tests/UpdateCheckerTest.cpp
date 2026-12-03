#include "MockHttp.h"
#include "SignedReleases.h"
#include "ReleaseManifest.h"
#include "UpdateChecker.h"
#include "UpdateDownloader.h"
#include "UpdatePolicy.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <memory>
#include <optional>

using namespace surr;


/**
 * A verificação de versão nova e a preparação da pasta para o ajudante. A
 * fonte é o servidor falso no mesmo desenho de endereços das releases do
 * GitHub; a assinatura é de verdade (gpg e gpgv com uma chave descartável).
 */
class UpdateCheckerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void findsANewerSignedVersion();
    void upToDateIsASingleRequest();
    void compiledInstallComparesTheAppVersion();
    void refusesWhatTheKeyDidNotSign_data();
    void refusesWhatTheKeyDidNotSign();
    void reportsNetworkProblems_data();
    void reportsNetworkProblems();
    void followsOnlyAllowedRedirects();
    void refusesAnInsecureSourceWithoutAsking();
    void reportsAMissingGpgv();
    void cancelSilencesTheCallback();
    void fetchesTheReleaseOfAVersion();

    void preparesTheDirectoryForTheHelper();
    void refusesWhenThereIsNoWayBack_data();
    void refusesWhenThereIsNoWayBack();
    void refusesACorruptPackage();

    void schedulesWithBackoffAndJitter_data();
    void schedulesWithBackoffAndJitter();
    void notifiesAtMostTwiceADay_data();
    void notifiesAtMostTwiceADay();

private:
    UpdateSource source() const;
    std::optional<UpdateCheck> runCheck(UpdateChecker &checker, const QString &installed, int timeoutMs = 20'000);
    void publish(const Release &r, bool asLatest);
    Release makeRelease(const QString &packageVersion);
    QByteArray sign(const QByteArray &data, const QString &fingerprint);

    SignedReleases m_signed;
    Release m_old;
    Release m_new;
    std::unique_ptr<MockHttp> m_http;
    QNetworkAccessManager m_nam;
};

QByteArray UpdateCheckerTest::sign(const QByteArray &data, const QString &fingerprint)
{
    return m_signed.sign(data, fingerprint);
}

Release UpdateCheckerTest::makeRelease(const QString &packageVersion)
{
    return m_signed.make(packageVersion);
}

void UpdateCheckerTest::publish(const Release &r, bool asLatest)
{
    SignedReleases::publish(*m_http, r, asLatest);
}

UpdateSource UpdateCheckerTest::source() const
{
    return m_signed.source(*m_http);
}

std::optional<UpdateCheck> UpdateCheckerTest::runCheck(UpdateChecker &checker, const QString &installed, int timeoutMs)
{
    std::optional<UpdateCheck> result;
    checker.check(installed, [&result](const UpdateCheck &r) { result = r; });
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, timeoutMs)) {
        // Cancelar antes de sair: o callback não pode escrever numa variável
        // que já saiu de escopo.
        checker.cancel();
        UpdateCheck timedOut;
        timedOut.code = QStringLiteral("o teste esperou demais");
        result = timedOut;
    }
    return result;
}

void UpdateCheckerTest::initTestCase()
{
    if (const QString missing = SignedReleases::missingTools(); !missing.isEmpty()) {
        QSKIP(qPrintable(QStringLiteral("sem %1 nesta máquina").arg(missing)));
    }
    QVERIFY(m_signed.setUp());
    m_old = makeRelease(QStringLiteral("0.9.0-1"));
    m_new = makeRelease(QStringLiteral("0.9.1-1"));
    QVERIFY(!m_old.manifest.isEmpty() && !m_new.signature.isEmpty() && !m_new.deb.isEmpty());
}

void UpdateCheckerTest::cleanupTestCase()
{
    m_signed.tearDown();
}

void UpdateCheckerTest::init()
{
    m_http = std::make_unique<MockHttp>();
    publish(m_old, false);
    publish(m_new, true);
}

void UpdateCheckerTest::findsANewerSignedVersion()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    const auto r = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(int(r->outcome), int(UpdateCheck::Outcome::Available));
    QCOMPARE(r->latestVersion, QStringLiteral("0.9.1"));
    QCOMPARE(r->release.manifest.packageVersion, QStringLiteral("0.9.1-1"));
    QCOMPARE(r->release.manifestBytes, m_new.manifest);
    QCOMPARE(r->release.signatureBytes, m_new.signature);
    // A assinatura veio do endereço da própria versão, não do "latest".
    QCOMPARE(m_http->requests.size(), 2);
    QCOMPARE(m_http->requests.at(1).path, QByteArray("/releases/download/v0.9.1/surr-atualizacao.json.sig"));
    QVERIFY(m_http->requests.at(0).headers.value("user-agent").startsWith("surr/"));
}

void UpdateCheckerTest::upToDateIsASingleRequest()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    const auto r = runCheck(checker, QStringLiteral("0.9.1-1"));
    QCOMPARE(int(r->outcome), int(UpdateCheck::Outcome::UpToDate));
    QCOMPARE(r->latestVersion, QStringLiteral("0.9.1"));
    QCOMPARE(m_http->requests.size(), 1);

    // Mais nova que a publicada (um build de teste): também está em dia.
    m_http->requests.clear();
    QCOMPARE(int(runCheck(checker, QStringLiteral("0.10.0-1"))->outcome), int(UpdateCheck::Outcome::UpToDate));
    QCOMPARE(m_http->requests.size(), 1);
}

void UpdateCheckerTest::compiledInstallComparesTheAppVersion()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    QCOMPARE(int(runCheck(checker, QStringLiteral("0.9.0"))->outcome), int(UpdateCheck::Outcome::Available));
    QCOMPARE(int(runCheck(checker, QStringLiteral("0.9.1"))->outcome), int(UpdateCheck::Outcome::UpToDate));
}

void UpdateCheckerTest::refusesWhatTheKeyDidNotSign_data()
{
    QTest::addColumn<QString>("problem");
    QTest::newRow("manifesto alterado") << "alterado";
    QTest::newRow("assinado por outra chave") << "outra-chave";
    QTest::newRow("chave fora da lista") << "fora-da-lista";
    QTest::newRow("assinatura vazia") << "vazia";
}

void UpdateCheckerTest::refusesWhatTheKeyDidNotSign()
{
    QFETCH(QString, problem);
    UpdateSource s = source();
    if (problem == QLatin1String("alterado")) {
        QByteArray tampered = m_new.manifest;
        tampered.replace("\"bytes\": ", "\"bytes\":  ");
        m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{200, tampered}};
    } else if (problem == QLatin1String("outra-chave")) {
        m_http->routes["/releases/download/v0.9.1/surr-atualizacao.json.sig"] = {{200, sign(m_new.manifest, m_signed.other)}};
    } else if (problem == QLatin1String("fora-da-lista")) {
        s.trustedFingerprints = {QStringLiteral("1111111111111111111111111111111111111111")};
    } else {
        m_http->routes["/releases/download/v0.9.1/surr-atualizacao.json.sig"] = {{200, QByteArray()}};
    }
    UpdateChecker checker(&m_nam);
    checker.setSource(s);
    const auto r = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(int(r->outcome), int(UpdateCheck::Outcome::Failed));
    QCOMPARE(r->code, QStringLiteral("signature"));
    QVERIFY(!r->message.isEmpty());
}

void UpdateCheckerTest::reportsNetworkProblems_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<int>("bodyBytes");
    QTest::addColumn<int>("delayMs");
    QTest::addColumn<QString>("code");
    QTest::newRow("ainda não publicada") << 404 << 2 << 0 << "not_published";
    QTest::newRow("erro do servidor") << 500 << 2 << 0 << "http";
    QTest::newRow("grande demais") << 200 << 40'000 << 0 << "too_large";
    QTest::newRow("demora") << 200 << 2 << 3'000 << "timeout";
    QTest::newRow("manifesto inválido") << 200 << 2 << 0 << "manifest";
}

void UpdateCheckerTest::reportsNetworkProblems()
{
    QFETCH(int, status);
    QFETCH(int, bodyBytes);
    QFETCH(int, delayMs);
    QFETCH(QString, code);
    m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{status, QByteArray(bodyBytes, '{'), delayMs}};
    UpdateSource s = source();
    s.timeoutMs = 1'000;
    UpdateChecker checker(&m_nam);
    checker.setSource(s);
    const auto r = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(int(r->outcome), int(UpdateCheck::Outcome::Failed));
    QCOMPARE(r->code, code);
    QVERIFY(!r->message.isEmpty());
}

void UpdateCheckerTest::followsOnlyAllowedRedirects()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    // Como o GitHub: latest → a versão. Dentro dos hosts permitidos, segue.
    const QByteArray versioned = m_http->base(QStringLiteral("/releases/download/v0.9.1/surr-atualizacao.json")).toUtf8();
    m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{302, QByteArray(), 0, versioned}};
    QCOMPARE(int(runCheck(checker, QStringLiteral("0.9.0-1"))->outcome), int(UpdateCheck::Outcome::Available));

    // Para outro host, não: nem um pedido sai para lá.
    m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{302, QByteArray(), 0, "https://example.invalid/x.json"}};
    const auto r = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(r->code, QStringLiteral("redirect_refused"));
}

void UpdateCheckerTest::refusesAnInsecureSourceWithoutAsking()
{
    UpdateSource s = source();
    s.allowLoopbackHttp = false; // o pacote de verdade: só https
    UpdateChecker checker(&m_nam);
    checker.setSource(s);
    const auto r = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(r->code, QStringLiteral("insecure"));
    QVERIFY(m_http->requests.isEmpty());
}

void UpdateCheckerTest::reportsAMissingGpgv()
{
    UpdateSource s = source();
    s.gpgv = QStringLiteral("/caminho/que/nao/existe/gpgv");
    UpdateChecker checker(&m_nam);
    checker.setSource(s);
    const auto r = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(r->code, QStringLiteral("gpgv"));
}

void UpdateCheckerTest::cancelSilencesTheCallback()
{
    m_http->routes["/releases/latest/download/surr-atualizacao.json"] = {{200, m_new.manifest, 300}};
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    bool called = false;
    checker.check(QStringLiteral("0.9.0-1"), [&called](const UpdateCheck &) { called = true; });
    checker.cancel();
    QTest::qWait(800);
    QVERIFY(!called);
}

void UpdateCheckerTest::fetchesTheReleaseOfAVersion()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    std::optional<UpdateCheck> r;
    checker.fetchRelease(QStringLiteral("0.9.0"), [&r](const UpdateCheck &c) { r = c; });
    QTRY_VERIFY_WITH_TIMEOUT(r.has_value(), 20'000);
    QCOMPARE(int(r->outcome), int(UpdateCheck::Outcome::Available));
    QCOMPARE(r->release.manifest.packageVersion, QStringLiteral("0.9.0-1"));

    // O manifesto de outra versão no endereço da 0.9.0 (assinado, mas não é ela).
    m_http->routes["/releases/download/v0.9.0/surr-atualizacao.json"] = {{200, m_new.manifest}};
    m_http->routes["/releases/download/v0.9.0/surr-atualizacao.json.sig"] = {{200, m_new.signature}};
    r.reset();
    checker.fetchRelease(QStringLiteral("0.9.0"), [&r](const UpdateCheck &c) { r = c; });
    QTRY_VERIFY_WITH_TIMEOUT(r.has_value(), 20'000);
    QCOMPARE(r->code, QStringLiteral("manifest"));
}

void UpdateCheckerTest::preparesTheDirectoryForTheHelper()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    const auto offer = runCheck(checker, QStringLiteral("0.9.0-1"));
    QCOMPARE(int(offer->outcome), int(UpdateCheck::Outcome::Available));

    QTemporaryDir work;
    const QString dir = work.filePath(QStringLiteral("atualizacao/0.9.1"));
    UpdateDownloader downloader(&m_nam);
    downloader.setSource(source());
    QSignalSpy prepared(&downloader, &UpdateDownloader::prepared);
    QSignalSpy failed(&downloader, &UpdateDownloader::failed);
    downloader.prepare(offer->release, QStringLiteral("0.9.0-1"), dir);
    QVERIFY(downloader.isActive());
    QTRY_VERIFY_WITH_TIMEOUT(!prepared.isEmpty() || !failed.isEmpty(), 30'000);
    QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().at(1).toString()));
    QCOMPARE(prepared.first().first().toString(), dir);
    QVERIFY(!downloader.isActive());

    QCOMPARE(readFile(dir + QStringLiteral("/novo.json")), m_new.manifest);
    QCOMPARE(readFile(dir + QStringLiteral("/novo.json.sig")), m_new.signature);
    QCOMPARE(readFile(dir + QStringLiteral("/novo.deb")), m_new.deb);
    QCOMPARE(readFile(dir + QStringLiteral("/anterior.json")), m_old.manifest);
    QCOMPARE(readFile(dir + QStringLiteral("/anterior.json.sig")), m_old.signature);
    QCOMPARE(readFile(dir + QStringLiteral("/anterior.deb")), m_old.deb);
    // Só o usuário lê e escreve: o ajudante exige que os arquivos sejam dele.
    QVERIFY(!(QFileInfo(dir).permissions() & (QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther)));
}

void UpdateCheckerTest::refusesWhenThereIsNoWayBack_data()
{
    QTest::addColumn<QString>("installed");
    QTest::newRow("versão sem manifesto") << "0.8.1-1";
    QTest::newRow("outra revisão da mesma versão") << "0.9.0-2";
    QTest::newRow("compilado, sem pacote") << "0.9.0";
}

void UpdateCheckerTest::refusesWhenThereIsNoWayBack()
{
    QFETCH(QString, installed);
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    const auto offer = runCheck(checker, QStringLiteral("0.9.0-1"));
    QTemporaryDir work;
    UpdateDownloader downloader(&m_nam);
    downloader.setSource(source());
    QSignalSpy failed(&downloader, &UpdateDownloader::failed);
    downloader.prepare(offer->release, installed, work.filePath(QStringLiteral("a")));
    QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 20'000);
    QCOMPARE(failed.first().first().toString(), QStringLiteral("rollback_unavailable"));
    // Nenhum megabyte da versão nova foi pedido.
    for (const MockHttp::Request &request : std::as_const(m_http->requests)) {
        QVERIFY(!request.path.endsWith(".deb"));
    }
}

void UpdateCheckerTest::refusesACorruptPackage()
{
    UpdateChecker checker(&m_nam);
    checker.setSource(source());
    const auto offer = runCheck(checker, QStringLiteral("0.9.0-1"));
    QByteArray corrupt = m_new.deb;
    corrupt[corrupt.size() - 1] = char(corrupt.at(corrupt.size() - 1) ^ 0x01);
    m_http->routes["/releases/download/v0.9.1/surr_0.9.1-1_amd64.deb"] = {{200, corrupt}};
    QTemporaryDir work;
    UpdateDownloader downloader(&m_nam);
    downloader.setSource(source());
    QSignalSpy prepared(&downloader, &UpdateDownloader::prepared);
    QSignalSpy failed(&downloader, &UpdateDownloader::failed);
    downloader.prepare(offer->release, QStringLiteral("0.9.0-1"), work.filePath(QStringLiteral("a")));
    QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 30'000);
    QCOMPARE(failed.first().first().toString(), QStringLiteral("hash_mismatch"));
    QVERIFY(prepared.isEmpty());
    QVERIFY(!QFileInfo::exists(work.filePath(QStringLiteral("a/novo.deb"))));
}

void UpdateCheckerTest::schedulesWithBackoffAndJitter_data()
{
    QTest::addColumn<int>("failures");
    QTest::addColumn<double>("jitter");
    QTest::addColumn<qint64>("expectedMs");
    const qint64 hour = 60 * 60 * 1000;
    QTest::newRow("em dia") << 0 << 0.0 << hour;
    QTest::newRow("uma falha") << 1 << 0.0 << 2 * hour;
    QTest::newRow("duas falhas") << 2 << 0.0 << 4 * hour;
    QTest::newRow("muitas falhas: teto de 4 h") << 9 << 0.0 << 4 * hour;
    QTest::newRow("variação para cima") << 0 << 1.0 << qint64(1.1 * hour);
    QTest::newRow("variação para baixo") << 0 << -1.0 << qint64(0.9 * hour);
    QTest::newRow("variação fora da faixa") << 0 << -7.0 << qint64(0.9 * hour);
}

void UpdateCheckerTest::schedulesWithBackoffAndJitter()
{
    QFETCH(int, failures);
    QFETCH(double, jitter);
    QFETCH(qint64, expectedMs);
    QCOMPARE(UpdatePolicy::nextCheckDelayMs(failures, jitter), expectedMs);
}

void UpdateCheckerTest::notifiesAtMostTwiceADay_data()
{
    QTest::addColumn<QString>("version");
    QTest::addColumn<QString>("skipped");
    QTest::addColumn<QString>("notified");
    QTest::addColumn<int>("hoursAgo"); ///< −1 = nunca avisou
    QTest::addColumn<bool>("notify");
    QTest::newRow("primeira vez") << "0.9.1" << "" << "" << -1 << true;
    QTest::newRow("pulada") << "0.9.1" << "0.9.1" << "" << -1 << false;
    QTest::newRow("a mesma, há 1 h") << "0.9.1" << "" << "0.9.1" << 1 << false;
    QTest::newRow("a mesma, há 11 h") << "0.9.1" << "" << "0.9.1" << 11 << false;
    QTest::newRow("a mesma, há 12 h") << "0.9.1" << "" << "0.9.1" << 12 << true;
    QTest::newRow("outra, há 1 h") << "0.9.2" << "" << "0.9.1" << 1 << true;
    QTest::newRow("pulou a anterior") << "0.9.2" << "0.9.1" << "0.9.1" << 1 << true;
    QTest::newRow("sem versão") << "" << "" << "" << -1 << false;
}

void UpdateCheckerTest::notifiesAtMostTwiceADay()
{
    QFETCH(QString, version);
    QFETCH(QString, skipped);
    QFETCH(QString, notified);
    QFETCH(int, hoursAgo);
    QFETCH(bool, notify);
    const QDateTime now(QDate(2026, 12, 3), QTime(15, 0), QTimeZone::UTC);
    const QDateTime at = hoursAgo < 0 ? QDateTime() : now.addSecs(-qint64(hoursAgo) * 3600);
    QCOMPARE(UpdatePolicy::shouldNotify(version, skipped, notified, at, now), notify);
}

QTEST_GUILESS_MAIN(UpdateCheckerTest)
#include "UpdateCheckerTest.moc"
