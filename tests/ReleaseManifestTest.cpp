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

// Outside the class on purpose: a raw string inside a class with Q_OBJECT
// can make moc lose the class (docs/learning/gotcha-moc-loses-class-with-odd-quote.md).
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

/// Runs a program to completion; standard output goes to @p out.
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

/// A minimal .deb, with only the control file.
QString buildDeb(const QString &dir, const QString &package, const QString &version)
{
    const QString root = dir + QStringLiteral("/root-") + package;
    QDir().mkpath(root + QStringLiteral("/DEBIAN"));
    QFile control(root + QStringLiteral("/DEBIAN/control"));
    if (!control.open(QIODevice::WriteOnly)) {
        return {};
    }
    control.write(QStringLiteral("Package: %1\nVersion: %2\nArchitecture: amd64\nMaintainer: Test <test@example.invalid>\n"
                                 "Description: test package\n")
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
 * The format the release publishes for the update. It is the boundary
 * between what comes from the network and what the root helper agrees to
 * install: version comparison follows dpkg (which is what installs), the
 * manifest only passes whole, and the signature only counts with the pinned
 * key.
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
    QTest::newRow("revision") << "0.9.0-1" << "0.9.0-2" << -1;
    QTest::newRow("number, not text") << "0.10.0-1" << "0.9.0-1" << 1;
    QTest::newRow("tilde before the version") << "0.9.0~test1-1" << "0.9.0-1" << -1;
    QTest::newRow("tilde between tests") << "0.9.0~test1-1" << "0.9.0~test2-1" << -1;
    QTest::newRow("double tilde") << "0.9.0~~-1" << "0.9.0~-1" << -1;
    QTest::newRow("no revision = revision 0") << "0.9.0" << "0.9.0-0" << 0;
    QTest::newRow("leading zero") << "0.9.0-1" << "0.9.0-01" << 0;
    QTest::newRow("epoch wins") << "1:0.1-1" << "0.9.0-1" << 1;
    QTest::newRow("sign after the end") << "0.9.0+dfsg-1" << "0.9.0-1" << 1;
    QTest::newRow("letter after the end") << "0.9.0a-1" << "0.9.0-1" << 1;
    QTest::newRow("equal") << "0.9.1-1" << "0.9.1-1" << 0;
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
        QSKIP("no dpkg on this machine");
    }
    // dpkg is what installs: surr's ordering cannot disagree with its own on
    // any pair, not even in the odd cases.
    const QStringList versions{
        QStringLiteral("0.8.1-1"),       QStringLiteral("0.9.0~test1-1"), QStringLiteral("0.9.0~test2-1"),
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

    QTest::newRow("common") << "0.9.0-1" << true;
    QTest::newRow("epoch") << "1:0.9.0-1" << true;
    QTest::newRow("test") << "0.9.0~test1-1" << true;
    QTest::newRow("no revision") << "0.9.0" << true;
    QTest::newRow("empty") << "" << false;
    QTest::newRow("letter at the start") << "a1.0-1" << false;
    QTest::newRow("empty revision") << "0.9.0-" << false;
    QTest::newRow("space") << "0.9 0-1" << false;
    QTest::newRow("semicolon") << "0.9.0-1;rm" << false;
    QTest::newRow("underscore") << "0.9.0_1" << false;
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
    QCOMPARE(ReleaseFormat::upstreamVersion(QStringLiteral("0.9.0~test1-1")), QStringLiteral("0.9.0~test1"));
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

    // A field this version does not know does not bring the manifest down:
    // it is how the format grows without changing its number.
    QJsonObject o = QJsonDocument::fromJson(validManifest()).object();
    o.insert(QStringLiteral("novelty"), QStringLiteral("anything"));
    QVERIFY(ReleaseManifest::parse(QJsonDocument(o).toJson()).has_value());
}

void ReleaseManifestTest::refusesBadManifests_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QJsonValue>("value");

    QTest::newRow("format 2") << "format" << QJsonValue(2);
    QTest::newRow("format as text") << "format" << QJsonValue(QStringLiteral("1"));
    QTest::newRow("no version") << "version" << QJsonValue(QJsonValue::Undefined);
    QTest::newRow("version with revision") << "version" << QJsonValue(QStringLiteral("0.9.1-1"));
    QTest::newRow("version with slash") << "version" << QJsonValue(QStringLiteral("../0.9.1"));
    QTest::newRow("no package") << "package" << QJsonValue(QJsonValue::Undefined);
    QTest::newRow("package of another version") << "package/version" << QJsonValue(QStringLiteral("0.9.2-1"));
    QTest::newRow("revision with letter") << "package/version" << QJsonValue(QStringLiteral("0.9.1-1a"));
    QTest::newRow("file with path") << "package/file" << QJsonValue(QStringLiteral("../surr_0.9.1-1_amd64.deb"));
    QTest::newRow("file of another package") << "package/file" << QJsonValue(QStringLiteral("other_0.9.1-1_amd64.deb"));
    QTest::newRow("architecture with slash") << "package/architecture" << QJsonValue(QStringLiteral("amd/64"));
    QTest::newRow("uppercase checksum") << "package/sha256"
                                    << QJsonValue(QStringLiteral("3BF84E5B80BB4010BA4301353A073AB13BF84E5B80BB4010BA4301353A073AB1"));
    QTest::newRow("short checksum") << "package/sha256" << QJsonValue(QStringLiteral("3bf84e5b"));
    QTest::newRow("zero size") << "package/bytes" << QJsonValue(0);
    QTest::newRow("fractional size") << "package/bytes" << QJsonValue(10.5);
    QTest::newRow("size as text") << "package/bytes" << QJsonValue(QStringLiteral("8123254"));
    QTest::newRow("huge size") << "package/bytes" << QJsonValue(1e12);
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
        QSKIP("no dpkg-deb on this machine");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString deb = buildDeb(dir.path(), QStringLiteral("surr"), QStringLiteral("0.9.0~test1-1"));
    QVERIFY(!deb.isEmpty());

    QByteArray json;
    QCOMPARE(run(QStringLiteral("bash"), {QStringLiteral(SURR_SOURCE_DIR "/tools/update/manifest.sh"), deb}, &json), 0);
    QString error;
    const auto m = ReleaseManifest::parse(json, &error);
    QVERIFY2(m.has_value(), qPrintable(error));
    QCOMPARE(m->version, QStringLiteral("0.9.0~test1"));
    QCOMPARE(m->packageVersion, QStringLiteral("0.9.0~test1-1"));
    QCOMPARE(m->packageFile, QStringLiteral("surr_0.9.0~test1-1_amd64.deb"));
    QCOMPARE(m->sha256, ReleaseFormat::sha256OfFile(deb));
    QCOMPARE(m->bytes, QFileInfo(deb).size());
}

void ReleaseManifestTest::generatorRefusesOtherPackages()
{
    if (QStandardPaths::findExecutable(QStringLiteral("dpkg-deb")).isEmpty()) {
        QSKIP("no dpkg-deb on this machine");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString deb = buildDeb(dir.path(), QStringLiteral("other"), QStringLiteral("0.9.0-1"));
    QVERIFY(!deb.isEmpty());
    QCOMPARE(run(QStringLiteral("bash"), {QStringLiteral(SURR_SOURCE_DIR "/tools/update/manifest.sh"), deb}), 1);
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
    QTest::newRow("good") << 0 << good << true;
    QTest::newRow("good, without the primary") << 0
                                         << QByteArray("[GNUPG:] GOODSIG X Surr\n[GNUPG:] VALIDSIG " + trusted
                                                       + " 2026-12-03 1764790000 0 4 0 22 10 00\n")
                                         << true;
    QTest::newRow("unknown key") << 0
                                        << QByteArray("[GNUPG:] GOODSIG X Outro\n[GNUPG:] VALIDSIG " + other
                                                      + " 2026-12-03 1764790000 0 4 0 22 10 00 " + other + "\n")
                                        << false;
    QTest::newRow("altered data") << 1 << QByteArray("[GNUPG:] NEWSIG\n[GNUPG:] BADSIG 7C8D9E0F1A2B3C4D Surr\n") << false;
    QTest::newRow("exit 0 with a bad one") << 0 << QByteArray(good + "[GNUPG:] BADSIG 7C8D Surr\n") << false;
    QTest::newRow("expired key") << 0 << QByteArray(good + "[GNUPG:] EXPKEYSIG 7C8D Surr\n") << false;
    QTest::newRow("revoked key") << 0 << QByteArray(good + "[GNUPG:] REVKEYSIG 7C8D Surr\n") << false;
    QTest::newRow("missing key") << 2 << QByteArray("[GNUPG:] ERRSIG 7C8D 22 10 00 1764790000 9 -\n[GNUPG:] NO_PUBKEY 7C8D\n")
                                 << false;
    QTest::newRow("non-zero exit") << 2 << good << false;
    QTest::newRow("nothing") << 0 << QByteArray() << false;
    QTest::newRow("garbage before") << 0 << QByteArray("gpgv: Signature made…\n" + good) << true;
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
        QSKIP("no gpg or gpgv on this machine");
    }
    // Throwaway key, in a folder of its own: nothing from the user's keyring.
    QTemporaryDir home;
    QVERIFY(home.isValid());
    QFile::setPermissions(home.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GNUPGHOME"), home.path());
    const QStringList batch{QStringLiteral("--batch"), QStringLiteral("--pinentry-mode"), QStringLiteral("loopback"),
                            QStringLiteral("--passphrase"), QString()};
    QCOMPARE(run(gpg, batch + QStringList{QStringLiteral("--quick-gen-key"), QStringLiteral("surr test <test@example.invalid>"),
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

    const QString keyring = home.filePath(QStringLiteral("key.gpg"));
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

    // Another key in the list: the signature checks out, but it is not from whoever surr trusts.
    QVERIFY(!verify({QStringLiteral("1111111111111111111111111111111111111111")}).valid);

    // One byte changed in the manifest breaks the signature.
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
