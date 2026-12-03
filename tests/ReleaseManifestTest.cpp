#include "ReleaseManifest.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

namespace {

// Fora da classe de propósito: string crua dentro de uma classe com Q_OBJECT
// pode fazer o moc perder a classe (docs/learning/gotcha-moc-perde-a-classe-com-aspa-impar.md).
QByteArray validManifest()
{
    return QByteArrayLiteral(R"({
  "format": 1,
  "version": "0.9.1",
  "package": {
    "file": "surr_0.9.1-1_amd64.deb",
    "version": "0.9.1-1",
    "architecture": "amd64",
    "sha256": "3bf84e5b80bb4010ba4301353a073ab13bf84e5b80bb4010ba4301353a073ab1",
    "bytes": 8123254
  }
})");
}

/// Roda um programa até o fim; saída padrão em @p out.
int run(const QString &program, const QStringList &args, QByteArray *out = nullptr,
        const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment())
{
    QProcess p;
    p.setProcessEnvironment(env);
    p.start(program, args);
    if (!p.waitForFinished(60'000)) {
        p.kill();
        return -1;
    }
    if (out) {
        *out = p.readAllStandardOutput();
    }
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}

/// Um .deb mínimo, só com o controle.
QString buildDeb(const QString &dir, const QString &package, const QString &version)
{
    const QString root = dir + QStringLiteral("/raiz-") + package;
    QDir().mkpath(root + QStringLiteral("/DEBIAN"));
    QFile control(root + QStringLiteral("/DEBIAN/control"));
    if (!control.open(QIODevice::WriteOnly)) {
        return {};
    }
    control.write(QStringLiteral("Package: %1\nVersion: %2\nArchitecture: amd64\nMaintainer: Teste <teste@example.invalid>\n"
                                 "Description: pacote de teste\n")
                      .arg(package, version)
                      .toUtf8());
    control.close();
    const QString deb = dir + QStringLiteral("/%1_%2_amd64.deb").arg(package, version);
    if (run(QStringLiteral("dpkg-deb"), {QStringLiteral("--root-owner-group"), QStringLiteral("--build"), root, deb}) != 0) {
        return {};
    }
    return deb;
}

} // namespace

/**
 * O formato que a release publica para a atualização. É a fronteira entre o
 * que vem da rede e o que o ajudante root aceita instalar: a comparação de
 * versões segue o dpkg (que é quem instala), o manifesto só passa inteiro, e a
 * assinatura só vale com a chave fixada.
 */
class ReleaseManifestTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void comparesLikeDpkg_data();
    void comparesLikeDpkg();
    void agreesWithDpkgOnEveryPair();
    void validVersions_data();
    void validVersions();
    void upstreamVersion();
    void parsesTheManifest();
    void refusesBadManifests_data();
    void refusesBadManifests();
    void generatorOutputIsAccepted();
    void generatorRefusesOtherPackages();
    void gpgvStatus_data();
    void gpgvStatus();
    void realSignatureRoundTrip();
};

void ReleaseManifestTest::comparesLikeDpkg_data()
{
    QTest::addColumn<QString>("a");
    QTest::addColumn<QString>("b");
    QTest::addColumn<int>("sign");

    QTest::newRow("patch") << "0.9.0-1" << "0.9.1-1" << -1;
    QTest::newRow("revisão") << "0.9.0-1" << "0.9.0-2" << -1;
    QTest::newRow("número, não texto") << "0.10.0-1" << "0.9.0-1" << 1;
    QTest::newRow("til antes da versão") << "0.9.0~teste1-1" << "0.9.0-1" << -1;
    QTest::newRow("til entre testes") << "0.9.0~teste1-1" << "0.9.0~teste2-1" << -1;
    QTest::newRow("til duplo") << "0.9.0~~-1" << "0.9.0~-1" << -1;
    QTest::newRow("sem revisão = revisão 0") << "0.9.0" << "0.9.0-0" << 0;
    QTest::newRow("zero à esquerda") << "0.9.0-1" << "0.9.0-01" << 0;
    QTest::newRow("época vence") << "1:0.1-1" << "0.9.0-1" << 1;
    QTest::newRow("sinal depois do fim") << "0.9.0+dfsg-1" << "0.9.0-1" << 1;
    QTest::newRow("letra depois do fim") << "0.9.0a-1" << "0.9.0-1" << 1;
    QTest::newRow("igual") << "0.9.1-1" << "0.9.1-1" << 0;
}

void ReleaseManifestTest::comparesLikeDpkg()
{
    QFETCH(QString, a);
    QFETCH(QString, b);
    QFETCH(int, sign);
    const int r = ReleaseFormat::compareVersions(a, b);
    QCOMPARE((r > 0) - (r < 0), sign);
    const int back = ReleaseFormat::compareVersions(b, a);
    QCOMPARE((back > 0) - (back < 0), -sign);
}

void ReleaseManifestTest::agreesWithDpkgOnEveryPair()
{
    if (QStandardPaths::findExecutable(QStringLiteral("dpkg")).isEmpty()) {
        QSKIP("sem dpkg nesta máquina");
    }
    // Quem instala é o dpkg: a ordem do surr não pode discordar da dele em
    // nenhum par, nem nos casos estranhos.
    const QStringList versions{
        QStringLiteral("0.8.1-1"),       QStringLiteral("0.9.0~teste1-1"), QStringLiteral("0.9.0~teste2-1"),
        QStringLiteral("0.9.0~-1"),      QStringLiteral("0.9.0-1"),        QStringLiteral("0.9.0-2"),
        QStringLiteral("0.9.0-10"),      QStringLiteral("0.9.0+b1-1"),     QStringLiteral("0.9.0a-1"),
        QStringLiteral("0.9.1-1"),       QStringLiteral("0.10.0-1"),       QStringLiteral("1:0.1.0-1"),
        QStringLiteral("0.9"),           QStringLiteral("0.09.0-1"),
    };
    for (const QString &a : versions) {
        for (const QString &b : versions) {
            const int lt = run(QStringLiteral("dpkg"), {QStringLiteral("--compare-versions"), a, QStringLiteral("lt"), b});
            const int gt = run(QStringLiteral("dpkg"), {QStringLiteral("--compare-versions"), a, QStringLiteral("gt"), b});
            const int dpkgSign = lt == 0 ? -1 : (gt == 0 ? 1 : 0);
            const int r = ReleaseFormat::compareVersions(a, b);
            QVERIFY2(((r > 0) - (r < 0)) == dpkgSign, qPrintable(a + QStringLiteral(" vs ") + b));
        }
    }
}

void ReleaseManifestTest::validVersions_data()
{
    QTest::addColumn<QString>("version");
    QTest::addColumn<bool>("valid");

    QTest::newRow("comum") << "0.9.0-1" << true;
    QTest::newRow("época") << "1:0.9.0-1" << true;
    QTest::newRow("teste") << "0.9.0~teste1-1" << true;
    QTest::newRow("sem revisão") << "0.9.0" << true;
    QTest::newRow("vazia") << "" << false;
    QTest::newRow("letra no começo") << "a1.0-1" << false;
    QTest::newRow("revisão vazia") << "0.9.0-" << false;
    QTest::newRow("espaço") << "0.9 0-1" << false;
    QTest::newRow("ponto e vírgula") << "0.9.0-1;rm" << false;
    QTest::newRow("sublinhado") << "0.9.0_1" << false;
}

void ReleaseManifestTest::validVersions()
{
    QFETCH(QString, version);
    QFETCH(bool, valid);
    QCOMPARE(ReleaseFormat::isValidVersion(version), valid);
}

void ReleaseManifestTest::upstreamVersion()
{
    QCOMPARE(ReleaseFormat::upstreamVersion(QStringLiteral("1:0.9.1-2")), QStringLiteral("0.9.1"));
    QCOMPARE(ReleaseFormat::upstreamVersion(QStringLiteral("0.9.1")), QStringLiteral("0.9.1"));
    QCOMPARE(ReleaseFormat::upstreamVersion(QStringLiteral("0.9.0~teste1-1")), QStringLiteral("0.9.0~teste1"));
}

void ReleaseManifestTest::parsesTheManifest()
{
    QString error;
    const auto m = ReleaseManifest::parse(validManifest(), &error);
    QVERIFY2(m.has_value(), qPrintable(error));
    QCOMPARE(m->version, QStringLiteral("0.9.1"));
    QCOMPARE(m->packageFile, QStringLiteral("surr_0.9.1-1_amd64.deb"));
    QCOMPARE(m->packageVersion, QStringLiteral("0.9.1-1"));
    QCOMPARE(m->architecture, QStringLiteral("amd64"));
    QCOMPARE(m->sha256.size(), 64);
    QCOMPARE(m->bytes, qint64(8123254));
    QVERIFY(error.isEmpty());

    // Campo que esta versão não conhece não derruba o manifesto: é como o
    // formato cresce sem trocar de número.
    QJsonObject o = QJsonDocument::fromJson(validManifest()).object();
    o.insert(QStringLiteral("novidade"), QStringLiteral("qualquer"));
    QVERIFY(ReleaseManifest::parse(QJsonDocument(o).toJson()).has_value());
}

void ReleaseManifestTest::refusesBadManifests_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QJsonValue>("value");

    QTest::newRow("formato 2") << "format" << QJsonValue(2);
    QTest::newRow("formato em texto") << "format" << QJsonValue(QStringLiteral("1"));
    QTest::newRow("sem versão") << "version" << QJsonValue(QJsonValue::Undefined);
    QTest::newRow("versão com revisão") << "version" << QJsonValue(QStringLiteral("0.9.1-1"));
    QTest::newRow("versão com barra") << "version" << QJsonValue(QStringLiteral("../0.9.1"));
    QTest::newRow("sem pacote") << "package" << QJsonValue(QJsonValue::Undefined);
    QTest::newRow("pacote de outra versão") << "package/version" << QJsonValue(QStringLiteral("0.9.2-1"));
    QTest::newRow("revisão com letra") << "package/version" << QJsonValue(QStringLiteral("0.9.1-1a"));
    QTest::newRow("arquivo com caminho") << "package/file" << QJsonValue(QStringLiteral("../surr_0.9.1-1_amd64.deb"));
    QTest::newRow("arquivo de outro pacote") << "package/file" << QJsonValue(QStringLiteral("outro_0.9.1-1_amd64.deb"));
    QTest::newRow("arquitetura com barra") << "package/architecture" << QJsonValue(QStringLiteral("amd/64"));
    QTest::newRow("soma maiúscula") << "package/sha256"
                                    << QJsonValue(QStringLiteral("3BF84E5B80BB4010BA4301353A073AB13BF84E5B80BB4010BA4301353A073AB1"));
    QTest::newRow("soma curta") << "package/sha256" << QJsonValue(QStringLiteral("3bf84e5b"));
    QTest::newRow("tamanho zero") << "package/bytes" << QJsonValue(0);
    QTest::newRow("tamanho quebrado") << "package/bytes" << QJsonValue(10.5);
    QTest::newRow("tamanho em texto") << "package/bytes" << QJsonValue(QStringLiteral("8123254"));
    QTest::newRow("tamanho enorme") << "package/bytes" << QJsonValue(1e12);
}

void ReleaseManifestTest::refusesBadManifests()
{
    QFETCH(QString, path);
    QFETCH(QJsonValue, value);
    QJsonObject root = QJsonDocument::fromJson(validManifest()).object();
    const QStringList parts = path.split(QLatin1Char('/'));
    if (parts.size() == 1) {
        if (value.isUndefined()) {
            root.remove(path);
        } else {
            root.insert(path, value);
        }
    } else {
        QJsonObject package = root.value(parts.first()).toObject();
        package.insert(parts.last(), value);
        root.insert(parts.first(), package);
    }
    QString error;
    QVERIFY(!ReleaseManifest::parse(QJsonDocument(root).toJson(), &error).has_value());
    QVERIFY(!error.isEmpty());
}

void ReleaseManifestTest::generatorOutputIsAccepted()
{
    if (QStandardPaths::findExecutable(QStringLiteral("dpkg-deb")).isEmpty()) {
        QSKIP("sem dpkg-deb nesta máquina");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString deb = buildDeb(dir.path(), QStringLiteral("surr"), QStringLiteral("0.9.0~teste1-1"));
    QVERIFY(!deb.isEmpty());

    QByteArray json;
    QCOMPARE(run(QStringLiteral("bash"), {QStringLiteral(SURR_SOURCE_DIR "/tools/atualizacao/manifesto.sh"), deb}, &json), 0);
    QString error;
    const auto m = ReleaseManifest::parse(json, &error);
    QVERIFY2(m.has_value(), qPrintable(error));
    QCOMPARE(m->version, QStringLiteral("0.9.0~teste1"));
    QCOMPARE(m->packageVersion, QStringLiteral("0.9.0~teste1-1"));
    QCOMPARE(m->packageFile, QStringLiteral("surr_0.9.0~teste1-1_amd64.deb"));
    QCOMPARE(m->sha256, ReleaseFormat::sha256OfFile(deb));
    QCOMPARE(m->bytes, QFileInfo(deb).size());
}

void ReleaseManifestTest::generatorRefusesOtherPackages()
{
    if (QStandardPaths::findExecutable(QStringLiteral("dpkg-deb")).isEmpty()) {
        QSKIP("sem dpkg-deb nesta máquina");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString deb = buildDeb(dir.path(), QStringLiteral("outro"), QStringLiteral("0.9.0-1"));
    QVERIFY(!deb.isEmpty());
    QCOMPARE(run(QStringLiteral("bash"), {QStringLiteral(SURR_SOURCE_DIR "/tools/atualizacao/manifesto.sh"), deb}), 1);
}

void ReleaseManifestTest::gpgvStatus_data()
{
    QTest::addColumn<int>("exitCode");
    QTest::addColumn<QByteArray>("status");
    QTest::addColumn<bool>("valid");

    const QByteArray trusted = "8DFC3A2B1E4F5A6B7C8D9E0F1A2B3C4D5E6F7A8B";
    const QByteArray other = "1111111111111111111111111111111111111111";
    const QByteArray good = "[GNUPG:] NEWSIG\n"
                            "[GNUPG:] GOODSIG 7C8D9E0F1A2B3C4D Surr\n"
                            "[GNUPG:] VALIDSIG " + trusted + " 2026-12-03 1764790000 0 4 0 22 10 00 " + trusted + "\n";
    QTest::newRow("boa") << 0 << good << true;
    QTest::newRow("boa, sem a primária") << 0
                                         << QByteArray("[GNUPG:] GOODSIG X Surr\n[GNUPG:] VALIDSIG " + trusted
                                                       + " 2026-12-03 1764790000 0 4 0 22 10 00\n")
                                         << true;
    QTest::newRow("chave desconhecida") << 0
                                        << QByteArray("[GNUPG:] GOODSIG X Outro\n[GNUPG:] VALIDSIG " + other
                                                      + " 2026-12-03 1764790000 0 4 0 22 10 00 " + other + "\n")
                                        << false;
    QTest::newRow("dados alterados") << 1 << QByteArray("[GNUPG:] NEWSIG\n[GNUPG:] BADSIG 7C8D9E0F1A2B3C4D Surr\n") << false;
    QTest::newRow("saída 0 com uma ruim") << 0 << QByteArray(good + "[GNUPG:] BADSIG 7C8D Surr\n") << false;
    QTest::newRow("chave vencida") << 0 << QByteArray(good + "[GNUPG:] EXPKEYSIG 7C8D Surr\n") << false;
    QTest::newRow("chave revogada") << 0 << QByteArray(good + "[GNUPG:] REVKEYSIG 7C8D Surr\n") << false;
    QTest::newRow("sem a chave") << 2 << QByteArray("[GNUPG:] ERRSIG 7C8D 22 10 00 1764790000 9 -\n[GNUPG:] NO_PUBKEY 7C8D\n")
                                 << false;
    QTest::newRow("saída diferente de 0") << 2 << good << false;
    QTest::newRow("nada") << 0 << QByteArray() << false;
    QTest::newRow("lixo antes") << 0 << QByteArray("gpgv: Assinatura feita…\n" + good) << true;
}

void ReleaseManifestTest::gpgvStatus()
{
    QFETCH(int, exitCode);
    QFETCH(QByteArray, status);
    QFETCH(bool, valid);
    const QStringList trusted{QStringLiteral("8DFC 3A2B 1E4F 5A6B 7C8D  9E0F 1A2B 3C4D 5E6F 7A8B")};
    const auto r = ReleaseFormat::checkGpgvStatus(exitCode, status, trusted);
    QCOMPARE(r.valid, valid);
    if (valid) {
        QCOMPARE(r.fingerprint, QStringLiteral("8DFC3A2B1E4F5A6B7C8D9E0F1A2B3C4D5E6F7A8B"));
        QVERIFY(r.problem.isEmpty());
    } else {
        QVERIFY(!r.problem.isEmpty());
    }
}

void ReleaseManifestTest::realSignatureRoundTrip()
{
    const QString gpg = QStandardPaths::findExecutable(QStringLiteral("gpg"));
    const QString gpgv = QStandardPaths::findExecutable(QStringLiteral("gpgv"));
    if (gpg.isEmpty() || gpgv.isEmpty()) {
        QSKIP("sem gpg ou gpgv nesta máquina");
    }
    // Chave descartável, numa pasta própria: nada do chaveiro do usuário.
    QTemporaryDir home;
    QVERIFY(home.isValid());
    QFile::setPermissions(home.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GNUPGHOME"), home.path());
    const QStringList batch{QStringLiteral("--batch"), QStringLiteral("--pinentry-mode"), QStringLiteral("loopback"),
                            QStringLiteral("--passphrase"), QString()};
    QCOMPARE(run(gpg, batch + QStringList{QStringLiteral("--quick-gen-key"), QStringLiteral("Teste do surr <teste@example.invalid>"),
                                          QStringLiteral("ed25519"), QStringLiteral("sign"), QStringLiteral("never")},
                 nullptr, env),
             0);
    QByteArray listing;
    QCOMPARE(run(gpg, {QStringLiteral("--batch"), QStringLiteral("--with-colons"), QStringLiteral("--list-keys")}, &listing, env), 0);
    QString fingerprint;
    for (const QByteArray &line : listing.split('\n')) {
        if (line.startsWith("fpr:")) {
            fingerprint = QString::fromLatin1(line.split(':').value(9));
            break;
        }
    }
    QVERIFY(!ReleaseFormat::normalizeFingerprint(fingerprint).isEmpty());

    const QString keyring = home.filePath(QStringLiteral("chave.gpg"));
    QCOMPARE(run(gpg, {QStringLiteral("--batch"), QStringLiteral("--output"), keyring, QStringLiteral("--export"), fingerprint},
                 nullptr, env),
             0);
    const QString data = home.filePath(QStringLiteral("surr-atualizacao.json"));
    {
        QFile f(data);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(validManifest());
    }
    QCOMPARE(run(gpg, batch + QStringList{QStringLiteral("--output"), data + QStringLiteral(".sig"), QStringLiteral("--detach-sign"), data},
                 nullptr, env),
             0);

    auto verify = [&](const QStringList &trusted) {
        QProcess p;
        p.setProcessEnvironment(env);
        p.start(gpgv, {QStringLiteral("--status-fd"), QStringLiteral("1"), QStringLiteral("--keyring"), keyring,
                       data + QStringLiteral(".sig"), data});
        p.waitForFinished(30'000);
        return ReleaseFormat::checkGpgvStatus(p.exitCode(), p.readAllStandardOutput(), trusted);
    };
    const auto good = verify({fingerprint});
    QVERIFY2(good.valid, qPrintable(good.problem));
    QCOMPARE(good.fingerprint, ReleaseFormat::normalizeFingerprint(fingerprint));

    // Outra chave na lista: a assinatura confere, mas não é de quem o surr confia.
    QVERIFY(!verify({QStringLiteral("1111111111111111111111111111111111111111")}).valid);

    // Um byte trocado no manifesto derruba a assinatura.
    {
        QFile f(data);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QByteArray content = f.readAll();
        content.replace("8123254", "8123255");
        f.seek(0);
        f.write(content);
    }
    QVERIFY(!verify({fingerprint}).valid);

    run(QStringLiteral("gpgconf"), {QStringLiteral("--kill"), QStringLiteral("gpg-agent")}, nullptr, env);
}

QTEST_GUILESS_MAIN(ReleaseManifestTest)
#include "ReleaseManifestTest.moc"
