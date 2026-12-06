#include "HelperSystem.h"
#include "ReleaseManifest.h"
#include "Transaction.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include <csignal>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

using namespace surr;
using namespace surr::helper;

namespace {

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

/// The helper's system: real gpgv and dpkg-deb; fake apt-get, dpkg and
/// dpkg-query ("fake:…"), with the installed package kept in memory.
class FakeSystem : public System
{
public:
    enum class Apt { Ok, FailUnchanged, FailHalfInstalled, OkButFilesDiffer };

    QString installed = QStringLiteral("0.9.0-1");
    QString status = QStringLiteral("ii");
    bool filesMatch = true;
    int simulateExit = 0;
    QList<Apt> aptPlan; ///< what each `apt-get install` does, in order; empty = Ok
    QStringList installs; ///< the real `apt-get install`s (without -s), with arguments

    Result run(const QString &program, const QStringList &args, int timeoutMs) override
    {
        if (!program.startsWith(QLatin1String("fake:"))) {
            return m_real.run(program, args, timeoutMs);
        }
        const QString tool = program.mid(5);
        Result r;
        r.exitCode = 0;
        if (tool == QLatin1String("dpkg-query")) {
            if (installed.isEmpty()) {
                r.exitCode = 1;
            } else {
                r.out = (status + QStringLiteral(" |") + installed).toUtf8();
            }
        } else if (tool == QLatin1String("dpkg")) {
            if (args == QStringList{QStringLiteral("--print-architecture")}) {
                r.out = "amd64\n";
            } else if (args.value(0) == QLatin1String("--compare-versions")) {
                const int c = ReleaseFormat::compareVersions(args.value(1), args.value(3));
                const QString op = args.value(2);
                const bool holds = (op == QLatin1String("gt") && c > 0) || (op == QLatin1String("lt") && c < 0)
                    || (op == QLatin1String("eq") && c == 0);
                r.exitCode = holds ? 0 : 1;
            } else if (args == QStringList{QStringLiteral("--verify"), QStringLiteral("surr")}) {
                r.out = filesMatch ? QByteArray() : QByteArrayLiteral("??5?????? /usr/bin/surr\n");
                r.exitCode = filesMatch ? 0 : 1;
            } else if (args == QStringList{QStringLiteral("--configure"), QStringLiteral("-a")}) {
                if (status == QLatin1String("iU")) {
                    status = QStringLiteral("ii"); // unpacked becomes configured
                }
            } else {
                r.exitCode = 2;
            }
        } else if (tool == QLatin1String("apt-get")) {
            if (args.contains(QStringLiteral("-s"))) {
                r.exitCode = simulateExit;
                return r;
            }
            installs << args.join(QLatin1Char(' '));
            QByteArray version;
            ::run(QStringLiteral("dpkg-deb"), {QStringLiteral("--field"), args.last(), QStringLiteral("Version")}, &version);
            const Apt behavior = aptPlan.isEmpty() ? Apt::Ok : aptPlan.takeFirst();
            switch (behavior) {
            case Apt::Ok:
                installed = QString::fromUtf8(version).trimmed();
                status = QStringLiteral("ii");
                filesMatch = true;
                break;
            case Apt::OkButFilesDiffer:
                installed = QString::fromUtf8(version).trimmed();
                status = QStringLiteral("ii");
                filesMatch = false;
                break;
            case Apt::FailUnchanged:
                r.exitCode = 100;
                r.err = "E: Could not get lock /var/lib/dpkg/lock-frontend";
                break;
            case Apt::FailHalfInstalled:
                installed = QString::fromUtf8(version).trimmed();
                status = QStringLiteral("iH");
                r.exitCode = 100;
                r.err = "dpkg: error processing archive";
                break;
            }
        } else {
            r.exitCode = 127;
        }
        return r;
    }

private:
    ProcessSystem m_real;
};

/// The supervisor: replies in order; empty = end of file.
class FakeChannel : public Channel
{
public:
    QStringList sent;
    QList<std::optional<QString>> replies;

    void send(const QString &line) override { sent << line; }
    std::optional<QString> receive(int) override { return replies.isEmpty() ? std::nullopt : replies.takeFirst(); }
};

} // namespace

/**
 * The root helper: only installs what the key signed, checked on its own
 * side, and goes back to the previous version on every failure — including
 * after "dying" at any stage, through the journal. The crash cases are the
 * heart of this test.
 */
class UpdateHelperTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void appliesAndCommits();
    void cancelsWithoutTouchingThePackage_data();
    void cancelsWithoutTouchingThePackage();
    void rollsBackWhenTheInstallFails_data();
    void rollsBackWhenTheInstallFails();
    void rollsBackWhenTheSupervisorSaysSoOrDisappears_data();
    void rollsBackWhenTheSupervisorSaysSoOrDisappears();
    void refusesBeforeInstalling_data();
    void refusesBeforeInstalling();
    void refusesWhenAnotherUpdateHoldsTheLock();
    void recoversFromACrashAtEveryStage_data();
    void recoversFromACrashAtEveryStage();
    void keepsTheJournalWhenTheRollbackFails();
    void refusesToGuessFromABadJournal_data();
    void refusesToGuessFromABadJournal();
    void finishesAPendingTransactionBeforeANewOne();
    void rollsBackEvenIfTheKeyringChanged();
    void abandonsTheJournalWhenThePackageChangedHands_data();
    void abandonsTheJournalWhenThePackageChangedHands();
    void refusesARollbackPackageThatChanged();
    void timeoutKillsTheWholeProcessGroup();

private:
    Config config() const;
    ApplyRequest request() const;
    bool sign(const QString &file, const QString &fingerprint) const;
    QString makeDeb(const QString &version) const;
    void stage(); ///< prepares the user's folder with the six files
    bool journalExists() const { return QFileInfo::exists(m_state + QStringLiteral("/transacao.json")); }
    int transactionDirs() const
    {
        return QDir(m_state).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size();
    }

    QTemporaryDir m_keys;
    QProcessEnvironment m_gpgEnv;
    QString m_keyring;
    QString m_trusted;
    QString m_other;
    std::unique_ptr<QTemporaryDir> m_work;
    QString m_source;
    QString m_state;
    QString m_newDeb;
    QString m_oldDeb;
};

Config UpdateHelperTest::config() const
{
    Config c;
    c.stateDir = m_state;
    c.keyring = m_keyring;
    c.trustedFingerprints = {m_trusted};
    c.gpgv = QStandardPaths::findExecutable(QStringLiteral("gpgv"));
    c.dpkgDeb = QStandardPaths::findExecutable(QStringLiteral("dpkg-deb"));
    c.aptGet = QStringLiteral("fake:apt-get");
    c.dpkg = QStringLiteral("fake:dpkg");
    c.dpkgQuery = QStringLiteral("fake:dpkg-query");
    c.commandTimeoutMs = 1000;
    return c;
}

ApplyRequest UpdateHelperTest::request() const
{
    ApplyRequest r;
    r.sourceDir = m_source;
    r.from = QStringLiteral("0.9.0-1");
    r.to = QStringLiteral("0.9.1-1");
    r.owner = ::getuid();
    return r;
}

bool UpdateHelperTest::sign(const QString &file, const QString &fingerprint) const
{
    QFile::remove(file + QStringLiteral(".sig"));
    return run(QStringLiteral("gpg"),
               {QStringLiteral("--batch"), QStringLiteral("--yes"), QStringLiteral("--pinentry-mode"),
                QStringLiteral("loopback"), QStringLiteral("--passphrase"), QString(), QStringLiteral("--local-user"),
                fingerprint, QStringLiteral("--output"), file + QStringLiteral(".sig"), QStringLiteral("--detach-sign"), file},
               nullptr, m_gpgEnv)
        == 0;
}

QString UpdateHelperTest::makeDeb(const QString &version) const
{
    const QString root = m_work->filePath(QStringLiteral("root-") + version);
    QDir().mkpath(root + QStringLiteral("/DEBIAN"));
    QDir().mkpath(root + QStringLiteral("/usr/share/surr-test"));
    QFile control(root + QStringLiteral("/DEBIAN/control"));
    if (!control.open(QIODevice::WriteOnly)) {
        return {};
    }
    control.write(QStringLiteral("Package: surr\nVersion: %1\nArchitecture: amd64\nMaintainer: Test <test@example.invalid>\n"
                                 "Description: test package\n")
                      .arg(version)
                      .toUtf8());
    control.close();
    QFile payload(root + QStringLiteral("/usr/share/surr-test/version"));
    if (!payload.open(QIODevice::WriteOnly)) {
        return {};
    }
    payload.write(version.toUtf8());
    payload.close();
    const QString deb = m_work->filePath(QStringLiteral("surr_%1_amd64.deb").arg(version));
    return run(QStringLiteral("dpkg-deb"), {QStringLiteral("--root-owner-group"), QStringLiteral("--build"), root, deb}) == 0
        ? deb
        : QString();
}

void UpdateHelperTest::stage()
{
    QDir().mkpath(m_source);
    const QList<QPair<QString, QString>> pairs{{QStringLiteral("novo"), m_newDeb}, {QStringLiteral("anterior"), m_oldDeb}};
    for (const auto &[prefix, deb] : pairs) {
        QByteArray manifest;
        QCOMPARE(run(QStringLiteral("bash"), {QStringLiteral(SURR_SOURCE_DIR "/tools/update/manifest.sh"), deb}, &manifest), 0);
        const QString json = m_source + QLatin1Char('/') + prefix + QStringLiteral(".json");
        QFile out(json);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(manifest);
        out.close();
        QVERIFY(sign(json, m_trusted));
        QFile::remove(m_source + QLatin1Char('/') + prefix + QStringLiteral(".deb"));
        QVERIFY(QFile::copy(deb, m_source + QLatin1Char('/') + prefix + QStringLiteral(".deb")));
    }
}

void UpdateHelperTest::initTestCase()
{
    if (QStandardPaths::findExecutable(QStringLiteral("gpg")).isEmpty()
        || QStandardPaths::findExecutable(QStringLiteral("gpgv")).isEmpty()
        || QStandardPaths::findExecutable(QStringLiteral("dpkg-deb")).isEmpty()) {
        QSKIP("no gpg, gpgv or dpkg-deb on this machine");
    }
    QVERIFY(m_keys.isValid());
    QFile::setPermissions(m_keys.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    m_gpgEnv = QProcessEnvironment::systemEnvironment();
    m_gpgEnv.insert(QStringLiteral("GNUPGHOME"), m_keys.path());
    auto generate = [this](const QString &uid) {
        run(QStringLiteral("gpg"),
            {QStringLiteral("--batch"), QStringLiteral("--pinentry-mode"), QStringLiteral("loopback"),
             QStringLiteral("--passphrase"), QString(), QStringLiteral("--quick-gen-key"), uid, QStringLiteral("ed25519"),
             QStringLiteral("sign"), QStringLiteral("never")},
            nullptr, m_gpgEnv);
        QByteArray listing;
        run(QStringLiteral("gpg"), {QStringLiteral("--batch"), QStringLiteral("--with-colons"), QStringLiteral("--list-keys"), uid},
            &listing, m_gpgEnv);
        for (const QByteArray &line : listing.split('\n')) {
            if (line.startsWith("fpr:")) {
                return QString::fromLatin1(line.split(':').value(9));
            }
        }
        return QString();
    };
    m_trusted = generate(QStringLiteral("surr key (test) <surr@example.invalid>"));
    m_other = generate(QStringLiteral("Other key (test) <other@example.invalid>"));
    QVERIFY(!m_trusted.isEmpty() && !m_other.isEmpty());
    // The "installed" keyring has both keys: the other one signs correctly,
    // but is not in the fixed list. It is the case of someone putting a key in
    // the keyring.
    m_keyring = m_keys.filePath(QStringLiteral("keyring.gpg"));
    QCOMPARE(run(QStringLiteral("gpg"), {QStringLiteral("--batch"), QStringLiteral("--output"), m_keyring,
                                         QStringLiteral("--export"), m_trusted, m_other},
                 nullptr, m_gpgEnv),
             0);
}

void UpdateHelperTest::cleanupTestCase()
{
    run(QStringLiteral("gpgconf"), {QStringLiteral("--kill"), QStringLiteral("gpg-agent")}, nullptr, m_gpgEnv);
}

void UpdateHelperTest::init()
{
    m_work = std::make_unique<QTemporaryDir>();
    QVERIFY(m_work->isValid());
    m_source = m_work->filePath(QStringLiteral("user"));
    m_state = m_work->filePath(QStringLiteral("state"));
    m_newDeb = makeDeb(QStringLiteral("0.9.1-1"));
    m_oldDeb = makeDeb(QStringLiteral("0.9.0-1"));
    QVERIFY(!m_newDeb.isEmpty() && !m_oldDeb.isEmpty());
    stage();
}

void UpdateHelperTest::appliesAndCommits()
{
    FakeSystem system;
    FakeChannel channel;
    channel.replies = {QStringLiteral("install"), QStringLiteral("commit")};
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitDone));
    QCOMPARE(channel.sent.value(0), QStringLiteral("surr-update-helper 1"));
    QVERIFY(channel.sent.contains(QStringLiteral("ready")));
    QVERIFY(channel.sent.contains(QStringLiteral("installed 0.9.1-1")));
    QCOMPARE(channel.sent.last(), QStringLiteral("done committed"));
    QCOMPARE(system.installed, QStringLiteral("0.9.1-1"));
    QCOMPARE(system.installs.size(), 1);
    QVERIFY(system.installs.first().contains(QLatin1String("--no-remove")));
    QVERIFY(!system.installs.first().contains(QLatin1String("--allow-downgrades")));
    // What was installed is root's copy, not the file in the user's folder.
    QVERIFY(system.installs.first().endsWith(QLatin1String("/novo.deb")));
    QVERIFY(system.installs.first().startsWith(QStringLiteral("-y")));
    QVERIFY(!system.installs.first().contains(m_source));
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
}

void UpdateHelperTest::cancelsWithoutTouchingThePackage_data()
{
    QTest::addColumn<QString>("reply");
    QTest::newRow("end of file") << QString();
    QTest::newRow("cancel") << QStringLiteral("cancel");
    QTest::newRow("something else") << QStringLiteral("commit");
}

void UpdateHelperTest::cancelsWithoutTouchingThePackage()
{
    QFETCH(QString, reply);
    FakeSystem system;
    FakeChannel channel;
    if (!reply.isEmpty()) {
        channel.replies = {reply};
    }
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitCancelled));
    QCOMPARE(channel.sent.last(), QStringLiteral("done cancelled"));
    QVERIFY(system.installs.isEmpty());
    QCOMPARE(system.installed, QStringLiteral("0.9.0-1"));
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
}

void UpdateHelperTest::rollsBackWhenTheInstallFails_data()
{
    QTest::addColumn<int>("failure");
    QTest::addColumn<int>("installs");

    // apt busy: nothing changed, the previous one is intact and is not reinstalled.
    QTest::newRow("without touching the package") << int(FakeSystem::Apt::FailUnchanged) << 1;
    QTest::newRow("half installed") << int(FakeSystem::Apt::FailHalfInstalled) << 2;
    QTest::newRow("different files") << int(FakeSystem::Apt::OkButFilesDiffer) << 2;
}

void UpdateHelperTest::rollsBackWhenTheInstallFails()
{
    QFETCH(int, failure);
    QFETCH(int, installs);
    FakeSystem system;
    system.aptPlan = {FakeSystem::Apt(failure)};
    FakeChannel channel;
    channel.replies = {QStringLiteral("install")};
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitRolledBack));
    QCOMPARE(channel.sent.last(), QStringLiteral("done rolled-back install-failed"));
    QCOMPARE(system.installed, QStringLiteral("0.9.0-1"));
    QCOMPARE(system.status, QStringLiteral("ii"));
    QVERIFY(system.filesMatch);
    QCOMPARE(system.installs.size(), installs);
    if (installs == 2) {
        QVERIFY(system.installs.last().contains(QLatin1String("--allow-downgrades")));
        QVERIFY(system.installs.last().endsWith(QLatin1String("/anterior.deb")));
    }
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
}

void UpdateHelperTest::rollsBackWhenTheSupervisorSaysSoOrDisappears_data()
{
    QTest::addColumn<QString>("verdict");
    QTest::addColumn<QString>("reason");
    QTest::newRow("rollback") << QStringLiteral("rollback") << QStringLiteral("requested");
    QTest::newRow("disappeared") << QString() << QStringLiteral("no-answer");
    QTest::newRow("odd word") << QStringLiteral("committing") << QStringLiteral("unexpected");
}

void UpdateHelperTest::rollsBackWhenTheSupervisorSaysSoOrDisappears()
{
    QFETCH(QString, verdict);
    QFETCH(QString, reason);
    FakeSystem system;
    FakeChannel channel;
    channel.replies = {QStringLiteral("install")};
    if (!verdict.isEmpty()) {
        channel.replies << verdict;
    }
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitRolledBack));
    QCOMPARE(channel.sent.last(), QStringLiteral("done rolled-back ") + reason);
    QCOMPARE(system.installed, QStringLiteral("0.9.0-1"));
    QCOMPARE(system.installs.size(), 2);
    QVERIFY(!journalExists());
}

void UpdateHelperTest::refusesBeforeInstalling_data()
{
    QTest::addColumn<QString>("problem");
    QTest::addColumn<QString>("code");

    QTest::newRow("swapped package") << "swapped-package" << "package";
    // Same size, one byte changed in the data part (which dpkg-deb --show
    // does not even read): only the SHA-256 sum catches it.
    QTest::newRow("one byte changed") << "changed-byte" << "package";
    QTest::newRow("tampered manifest") << "tampered-manifest" << "signature";
    QTest::newRow("key not in the list") << "other-key" << "signature";
    QTest::newRow("no signature") << "no-signature" << "source";
    QTest::newRow("requested version differs") << "requested-version" << "manifest";
    QTest::newRow("new is not greater") << "not-greater" << "invalid-request";
    QTest::newRow("installed is another") << "installed-other" << "not-installed";
    QTest::newRow("symbolic link") << "link" << "source";
    QTest::newRow("different owner") << "owner" << "source";
    QTest::newRow("apt cannot resolve") << "simulation" << "simulate";
}

void UpdateHelperTest::refusesBeforeInstalling()
{
    QFETCH(QString, problem);
    QFETCH(QString, code);
    FakeSystem system;
    FakeChannel channel;
    channel.replies = {QStringLiteral("install"), QStringLiteral("commit")};
    ApplyRequest r = request();
    const QString newDeb = m_source + QStringLiteral("/novo.deb");
    const QString newJson = m_source + QStringLiteral("/novo.json");

    if (problem == QLatin1String("swapped-package")) {
        QFile f(newDeb);
        QVERIFY(f.open(QIODevice::Append));
        f.write("x");
    } else if (problem == QLatin1String("changed-byte")) {
        QFile f(newDeb);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.seek(f.size() - 1));
        char last = 0;
        QVERIFY(f.getChar(&last));
        QVERIFY(f.seek(f.size() - 1));
        QVERIFY(f.putChar(char(last ^ 0x01)));
    } else if (problem == QLatin1String("tampered-manifest")) {
        QFile f(newJson);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QByteArray content = f.readAll();
        content.replace("\"bytes\": ", "\"bytes\":  ");
        f.resize(0);
        f.write(content);
    } else if (problem == QLatin1String("other-key")) {
        QVERIFY(sign(newJson, m_other));
    } else if (problem == QLatin1String("no-signature")) {
        QFile::remove(newJson + QStringLiteral(".sig"));
    } else if (problem == QLatin1String("requested-version")) {
        r.to = QStringLiteral("0.9.2-1");
    } else if (problem == QLatin1String("not-greater")) {
        r.to = r.from;
    } else if (problem == QLatin1String("installed-other")) {
        system.installed = QStringLiteral("0.8.1-1");
    } else if (problem == QLatin1String("link")) {
        QFile::remove(newDeb);
        QVERIFY(QFile::link(m_newDeb, newDeb));
    } else if (problem == QLatin1String("owner")) {
        r.owner = ::getuid() + 1;
    } else if (problem == QLatin1String("simulation")) {
        system.simulateExit = 100;
    }

    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(r), int(ExitUsage));
    QVERIFY2(channel.sent.last().startsWith(QStringLiteral("error ") + code + QLatin1Char(' ')), qPrintable(channel.sent.last()));
    QVERIFY(!channel.sent.contains(QStringLiteral("ready")));
    QVERIFY(system.installs.isEmpty());
    QCOMPARE(system.installed, problem == QLatin1String("installed-other") ? QStringLiteral("0.8.1-1") : QStringLiteral("0.9.0-1"));
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
}

void UpdateHelperTest::refusesWhenAnotherUpdateHoldsTheLock()
{
    QDir().mkpath(m_state);
    const int other = ::open(QFile::encodeName(m_state + QStringLiteral("/.trava")).constData(), O_RDWR | O_CREAT, 0600);
    QVERIFY(other >= 0);
    QCOMPARE(::flock(other, LOCK_EX | LOCK_NB), 0);
    FakeSystem system;
    FakeChannel channel;
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitUsage));
    QVERIFY(channel.sent.last().startsWith(QStringLiteral("error busy")));
    QCOMPARE(t.recover(), int(ExitRecoveryFailed));
    ::close(other);
}

void UpdateHelperTest::recoversFromACrashAtEveryStage_data()
{
    QTest::addColumn<QString>("point");
    QTest::addColumn<int>("apt");          ///< what apt-get did before the crash
    QTest::addColumn<QString>("expected"); ///< version after the recover

    const int ok = int(FakeSystem::Apt::Ok);
    QTest::newRow("preparing") << "preparing" << ok << "0.9.0-1";
    QTest::newRow("prepared") << "prepared" << ok << "0.9.0-1";
    // Crash during apt-get: the recorded state is "installing", and the system
    // may have been left in any condition.
    QTest::newRow("installing, nothing changed") << "installing" << int(FakeSystem::Apt::FailUnchanged) << "0.9.0-1";
    QTest::newRow("installing, half installed") << "installing" << int(FakeSystem::Apt::FailHalfInstalled) << "0.9.0-1";
    QTest::newRow("installing, already installed") << "installing" << ok << "0.9.0-1";
    QTest::newRow("installation failed") << "install-failed" << int(FakeSystem::Apt::FailHalfInstalled) << "0.9.0-1";
    // Installed but not confirmed (crash during the check): it goes back.
    QTest::newRow("installed") << "installed" << ok << "0.9.0-1";
    QTest::newRow("committed") << "committed" << ok << "0.9.1-1";
}

void UpdateHelperTest::recoversFromACrashAtEveryStage()
{
    QFETCH(QString, point);
    QFETCH(int, apt);
    QFETCH(QString, expected);
    FakeSystem system;
    FakeChannel channel;
    channel.replies = {QStringLiteral("install"), QStringLiteral("commit")};
    Transaction t(config(), system, channel);
    t.setCrashPointForTesting(point);
    if (point == QLatin1String("installing")) {
        // The "crash" comes right after recording "installing"; the apt-get that
        // would have run leaves the system as the row asks.
        QCOMPARE(t.apply(request()), int(ExitSimulatedCrash));
        QJsonObject journal;
        {
            QFile f(m_state + QStringLiteral("/transacao.json"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            journal = QJsonDocument::fromJson(f.readAll()).object();
        }
        system.aptPlan = {FakeSystem::Apt(apt)};
        system.run(QStringLiteral("fake:apt-get"), {QStringLiteral("install"), journal.value(QLatin1String("dir")).toString()
                                                                                   + QStringLiteral("/novo.deb")},
                   0);
        system.installs.clear();
    } else {
        system.aptPlan = {FakeSystem::Apt(apt)};
        QCOMPARE(t.apply(request()), int(ExitSimulatedCrash));
    }
    QVERIFY(journalExists());

    // Another process (the boot unit) finds the journal.
    FakeChannel bootChannel;
    Transaction boot(config(), system, bootChannel);
    QCOMPARE(boot.recover(), int(ExitDone));
    QCOMPARE(system.installed, expected);
    QCOMPARE(system.status, QStringLiteral("ii"));
    QVERIFY(system.filesMatch);
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
    // And again: idempotent.
    QCOMPARE(boot.recover(), int(ExitDone));
}

void UpdateHelperTest::keepsTheJournalWhenTheRollbackFails()
{
    FakeSystem system;
    system.aptPlan = {FakeSystem::Apt::FailHalfInstalled, FakeSystem::Apt::FailHalfInstalled};
    FakeChannel channel;
    channel.replies = {QStringLiteral("install")};
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitRollbackFailed));
    QVERIFY(channel.sent.last().startsWith(QStringLiteral("error rollback-failed")));
    QVERIFY(journalExists());
    QFile f(m_state + QStringLiteral("/transacao.json"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("state")).toString(),
             QStringLiteral("rolling-back"));
    f.close();

    // On the next boot, with apt back to normal, the rollback finishes.
    FakeChannel bootChannel;
    Transaction boot(config(), system, bootChannel);
    QCOMPARE(boot.recover(), int(ExitDone));
    QCOMPARE(system.installed, QStringLiteral("0.9.0-1"));
    QCOMPARE(system.status, QStringLiteral("ii"));
    QVERIFY(!journalExists());
}

void UpdateHelperTest::refusesToGuessFromABadJournal_data()
{
    QTest::addColumn<QByteArray>("journal");
    QTest::newRow("garbage") << QByteArray("{ this is not json");
    QTest::newRow("new format") << QByteArray(R"({"format": 2, "state": "installed"})");
    QTest::newRow("folder outside") << QByteArray(R"({"format": 1, "state": "installed", "dir": "/etc", "from": "0.9.0-1"})");
    QTest::newRow("odd state") << QByteArray();
}

void UpdateHelperTest::refusesToGuessFromABadJournal()
{
    QFETCH(QByteArray, journal);
    QDir().mkpath(m_state);
    if (journal.isEmpty()) {
        journal = QStringLiteral(R"({"format": 1, "state": "thinking", "dir": "%1/20261203-120000-abcdef"})")
                      .arg(m_state)
                      .toUtf8();
    }
    {
        QFile f(m_state + QStringLiteral("/transacao.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(journal);
    }
    FakeSystem system;
    FakeChannel channel;
    Transaction t(config(), system, channel);
    QCOMPARE(t.recover(), int(ExitRecoveryFailed));
    QVERIFY(journalExists()); // stays for someone to look at
    QVERIFY(system.installs.isEmpty());
    QCOMPARE(t.apply(request()), int(ExitRecoveryFailed));
    QVERIFY(QFileInfo::exists(QStringLiteral("/etc")));
}

void UpdateHelperTest::finishesAPendingTransactionBeforeANewOne()
{
    FakeSystem system;
    {
        FakeChannel channel;
        channel.replies = {QStringLiteral("install")};
        Transaction crashed(config(), system, channel);
        crashed.setCrashPointForTesting(QStringLiteral("installed"));
        QCOMPARE(crashed.apply(request()), int(ExitSimulatedCrash));
        QCOMPARE(system.installed, QStringLiteral("0.9.1-1"));
    }
    FakeChannel channel;
    channel.replies = {QStringLiteral("install"), QStringLiteral("commit")};
    Transaction t(config(), system, channel);
    QCOMPARE(t.apply(request()), int(ExitDone));
    // The pending one went back to 0.9.0 (one more installation, with
    // --allow-downgrades) before the new one started from scratch.
    QCOMPARE(system.installs.size(), 3);
    QVERIFY(system.installs.at(1).contains(QLatin1String("--allow-downgrades")));
    QCOMPARE(system.installed, QStringLiteral("0.9.1-1"));
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
}

void UpdateHelperTest::rollsBackEvenIfTheKeyringChanged()
{
    // A new version that changes the key installs another keyring. The rollback
    // (and the boot one) checks the previous .deb by the journal's sum, not by
    // the key.
    const QString keyring = m_work->filePath(QStringLiteral("installed-keyring.gpg"));
    QVERIFY(QFile::copy(m_keyring, keyring));
    Config c = config();
    c.keyring = keyring;
    FakeSystem system;
    {
        FakeChannel channel;
        channel.replies = {QStringLiteral("install")};
        Transaction t(c, system, channel);
        t.setCrashPointForTesting(QStringLiteral("installed"));
        QCOMPARE(t.apply(request()), int(ExitSimulatedCrash));
    }
    {
        QFile f(keyring);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("keyring of the new version, without the old key");
    }
    FakeChannel bootChannel;
    Transaction boot(c, system, bootChannel);
    QCOMPARE(boot.recover(), int(ExitDone));
    QCOMPARE(system.installed, QStringLiteral("0.9.0-1"));
    QVERIFY(!journalExists());
}

void UpdateHelperTest::abandonsTheJournalWhenThePackageChangedHands_data()
{
    QTest::addColumn<QString>("now");
    QTest::newRow("another version installed by hand") << "0.9.5-1";
    QTest::newRow("package removed") << "";
}

void UpdateHelperTest::abandonsTheJournalWhenThePackageChangedHands()
{
    QFETCH(QString, now);
    FakeSystem system;
    {
        FakeChannel channel;
        channel.replies = {QStringLiteral("install")};
        Transaction t(config(), system, channel);
        t.setCrashPointForTesting(QStringLiteral("installed"));
        QCOMPARE(t.apply(request()), int(ExitSimulatedCrash));
    }
    // After the crash, the person sorted it out their own way.
    system.installed = now;
    system.status = QStringLiteral("ii");
    system.installs.clear();
    FakeChannel bootChannel;
    Transaction boot(config(), system, bootChannel);
    QCOMPARE(boot.recover(), int(ExitDone));
    QVERIFY(system.installs.isEmpty()); // did not undo their choice
    QCOMPARE(system.installed, now);
    QVERIFY(!journalExists());
    QCOMPARE(transactionDirs(), 0);
}

void UpdateHelperTest::refusesARollbackPackageThatChanged()
{
    FakeSystem system;
    {
        FakeChannel channel;
        channel.replies = {QStringLiteral("install")};
        Transaction t(config(), system, channel);
        t.setCrashPointForTesting(QStringLiteral("installed"));
        QCOMPARE(t.apply(request()), int(ExitSimulatedCrash));
    }
    const QStringList dirs = QDir(m_state).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    QCOMPARE(dirs.size(), 1);
    {
        QFile f(m_state + QLatin1Char('/') + dirs.first() + QStringLiteral("/anterior.deb"));
        QVERIFY(f.open(QIODevice::Append));
        f.write("x");
    }
    system.installs.clear();
    FakeChannel bootChannel;
    Transaction boot(config(), system, bootChannel);
    QCOMPARE(boot.recover(), int(ExitRollbackFailed));
    QVERIFY(system.installs.isEmpty());
    QVERIFY(journalExists()); // stays for someone to look at
}

void UpdateHelperTest::timeoutKillsTheWholeProcessGroup()
{
    // The apt-get deadline must take the child dpkg with it, otherwise it holds
    // the dpkg lock. Here, a bash that leaves a grandchild running.
    const QString pidFile = m_work->filePath(QStringLiteral("grandchild.pid"));
    ProcessSystem system;
    const System::Result r = system.run(QStringLiteral("/bin/bash"),
                                        {QStringLiteral("-c"), QStringLiteral("sleep 60 & echo $! > ") + pidFile
                                                                   + QStringLiteral("; wait")},
                                        500);
    QVERIFY(r.timedOut);
    QFile f(pidFile);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const pid_t grandchild = pid_t(f.readAll().trimmed().toInt());
    QVERIFY(grandchild > 0);
    // Dead (or a zombie already reaped by init): kill(pid, 0) fails.
    QTRY_VERIFY_WITH_TIMEOUT(::kill(grandchild, 0) != 0, 3000);
}

QTEST_GUILESS_MAIN(UpdateHelperTest)
#include "UpdateHelperTest.moc"
