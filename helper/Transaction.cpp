#include "Transaction.h"

#include "ReleaseManifest.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>

#include <cerrno>
#include <cstdio>
#include <cstring>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>

namespace surr::helper {

namespace {

constexpr int kJournalFormat = 1;
constexpr int kQuickMs = 60 * 1000;      ///< dpkg-query, dpkg-deb, gpgv
constexpr int kVerifyMs = 5 * 60 * 1000; ///< dpkg --verify
constexpr int kAptMs = 20 * 60 * 1000;   ///< apt-get, que pode baixar dependências
constexpr qint64 kMaxSignatureBytes = 64 * 1024;
/// FUSE_SUPER_MAGIC (linux/magic.h): sistema de arquivos de um processo do
/// usuário, que pode prender a leitura do root para sempre.
constexpr unsigned long kFuseMagic = 0x65735546;

/// Os arquivos que o supervisor deixa na pasta do usuário, sempre com estes
/// nomes: o ajudante nunca monta caminho com texto que veio da rede.
const char *const kSourceFiles[] = {"novo.json", "novo.json.sig", "novo.deb",
                                    "anterior.json", "anterior.json.sig", "anterior.deb"};

QString fileName(const char *name) { return QString::fromLatin1(name); }

/// As últimas linhas de uma saída longa (a do apt-get), para o log.
QString tail(const QByteArray &out, int lines = 6)
{
    QStringList all = QString::fromUtf8(out).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    while (all.size() > lines) {
        all.removeFirst();
    }
    return all.join(QStringLiteral(" | "));
}

bool fsyncPath(const QString &path)
{
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    const bool ok = ::fsync(fd) == 0;
    ::close(fd);
    return ok;
}

} // namespace

Transaction::Transaction(Config config, System &system, Channel &channel)
    : m_config(std::move(config))
    , m_system(system)
    , m_channel(channel)
{
}

void Transaction::log(const QString &message) const
{
    std::fprintf(stderr, "surr-update-helper: %s\n", qUtf8Printable(message));
    std::fflush(stderr);
}

bool Transaction::prepareStateDir(QString *error)
{
    if (!QDir().mkpath(m_config.stateDir)) {
        *error = QStringLiteral("não foi possível criar %1").arg(m_config.stateDir);
        return false;
    }
    // A pasta guarda o .deb da volta e o diário: tem de ser do próprio
    // ajudante (root) e não pode ser um link para outro lugar.
    struct stat st {};
    if (::lstat(QFile::encodeName(m_config.stateDir).constData(), &st) != 0 || !S_ISDIR(st.st_mode)
        || st.st_uid != ::geteuid()) {
        *error = QStringLiteral("%1 não é uma pasta própria").arg(m_config.stateDir);
        return false;
    }
    ::chmod(QFile::encodeName(m_config.stateDir).constData(), 0755);
    return true;
}

std::optional<QJsonObject> Transaction::readJournal(QString *error) const
{
    QFile file(m_config.stateDir + QLatin1Char('/') + journalName());
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("não deu para ler o diário");
        return std::nullopt;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.read(64 * 1024), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        *error = QStringLiteral("diário ilegível");
        return std::nullopt;
    }
    const QJsonObject journal = doc.object();
    if (journal.value(QLatin1String("format")).toInt() != kJournalFormat) {
        *error = QStringLiteral("formato de diário desconhecido");
        return std::nullopt;
    }
    // O diário só aponta para uma pasta de transação dentro do stateDir.
    static const QRegularExpression id(QStringLiteral("^[0-9]{8}-[0-9]{6}-[0-9a-f]{6}$"));
    const QString dir = journal.value(QLatin1String("dir")).toString();
    if (QFileInfo(dir).path() != m_config.stateDir || !id.match(QFileInfo(dir).fileName()).hasMatch()) {
        *error = QStringLiteral("o diário aponta para fora da pasta da atualização");
        return std::nullopt;
    }
    return journal;
}

bool Transaction::writeJournal(const QJsonObject &journal, QString *error)
{
    const QString path = m_config.stateDir + QLatin1Char('/') + journalName();
    const QString temporary = path + QStringLiteral(".novo");
    const QByteArray data = QJsonDocument(journal).toJson(QJsonDocument::Indented);
    // Arquivo novo, fsync, rename e fsync da pasta: depois de uma queda de
    // energia o diário é o antigo ou o novo, nunca um pedaço.
    const int fd = ::open(QFile::encodeName(temporary).constData(),
                          O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) {
        *error = QStringLiteral("não deu para gravar o diário: %1").arg(QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    qint64 written = 0;
    while (written < data.size()) {
        const ssize_t n = ::write(fd, data.constData() + written, size_t(data.size() - written));
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            break;
        }
        written += n;
    }
    const bool synced = ::fsync(fd) == 0;
    ::close(fd);
    if (written != data.size() || !synced
        || ::rename(QFile::encodeName(temporary).constData(), QFile::encodeName(path).constData()) != 0) {
        *error = QStringLiteral("não deu para gravar o diário");
        return false;
    }
    fsyncPath(m_config.stateDir);
    return true;
}

void Transaction::removeJournalAndDir(const QString &dir)
{
    if (!dir.isEmpty() && QFileInfo(dir).path() == m_config.stateDir) {
        QDir(dir).removeRecursively();
    }
    QFile::remove(m_config.stateDir + QLatin1Char('/') + journalName());
    fsyncPath(m_config.stateDir);
}

bool Transaction::copyFromUser(const QString &source, const QString &dest, qint64 maxBytes, uid_t owner,
                               QString *error)
{
    // O caminho vem de um processo do usuário. Sem seguir link no último nome,
    // só arquivo comum, só do próprio usuário e com tamanho limitado: o root
    // não lê nada que o usuário não pudesse ler, e o que ele copia é conferido
    // pela assinatura antes de qualquer uso.
    const int in = ::open(QFile::encodeName(source).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (in < 0) {
        *error = QStringLiteral("não deu para abrir %1").arg(QFileInfo(source).fileName());
        return false;
    }
    struct stat st {};
    struct statfs fs {};
    if (::fstat(in, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != owner || st.st_size > maxBytes
        || ::fstatfs(in, &fs) != 0 || static_cast<unsigned long>(fs.f_type) == kFuseMagic) {
        ::close(in);
        *error = QStringLiteral("%1 não é um arquivo comum do usuário dentro do limite").arg(QFileInfo(source).fileName());
        return false;
    }
    const int out = ::open(QFile::encodeName(dest).constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (out < 0) {
        ::close(in);
        *error = QStringLiteral("não deu para criar a cópia de %1").arg(QFileInfo(source).fileName());
        return false;
    }
    char buffer[64 * 1024];
    qint64 total = 0;
    bool ok = true;
    for (;;) {
        const ssize_t n = ::read(in, buffer, sizeof buffer);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            ok = false;
            break;
        }
        if (n == 0) {
            break;
        }
        total += n;
        // O arquivo pode crescer depois do fstat: o limite vale para o que é lido.
        if (total > maxBytes) {
            ok = false;
            break;
        }
        for (ssize_t done = 0; done < n;) {
            const ssize_t w = ::write(out, buffer + done, size_t(n - done));
            if (w < 0 && errno == EINTR) {
                continue;
            }
            if (w <= 0) {
                ok = false;
                break;
            }
            done += w;
        }
        if (!ok) {
            break;
        }
    }
    ok = ok && ::fsync(out) == 0;
    ::close(out);
    ::close(in);
    if (!ok) {
        QFile::remove(dest);
        *error = QStringLiteral("não deu para copiar %1").arg(QFileInfo(source).fileName());
    }
    return ok;
}

QString Transaction::installedVersion(QString *status)
{
    const System::Result r = m_system.run(m_config.dpkgQuery,
                                          {QStringLiteral("-W"), QStringLiteral("-f=${db:Status-Abbrev}|${Version}"),
                                           QStringLiteral("surr")},
                                          kQuickMs);
    if (r.timedOut || r.exitCode != 0) {
        if (status) {
            status->clear();
        }
        return {};
    }
    const QStringList parts = QString::fromUtf8(r.out).trimmed().split(QLatin1Char('|'));
    if (status) {
        *status = parts.value(0).trimmed();
    }
    return parts.value(1).trimmed();
}

QString Transaction::architecture()
{
    const System::Result r = m_system.run(m_config.dpkg, {QStringLiteral("--print-architecture")}, kQuickMs);
    return r.exitCode == 0 && !r.timedOut ? QString::fromUtf8(r.out).trimmed() : QString();
}

bool Transaction::verifyPair(const QString &dir, const QString &prefix, const QString &expectedVersion, QString *error)
{
    const QString manifestPath = dir + QLatin1Char('/') + prefix + QStringLiteral(".json");
    const QString signaturePath = manifestPath + QStringLiteral(".sig");
    const QString debPath = dir + QLatin1Char('/') + prefix + QStringLiteral(".deb");

    // 1. Assinatura, com o chaveiro instalado e a impressão digital fixa no
    // binário. A pasta do gpgv é da transação: nada no /root/.gnupg.
    const QString gnupgHome = dir + QStringLiteral("/gnupg");
    QDir().mkpath(gnupgHome);
    ::chmod(QFile::encodeName(gnupgHome).constData(), 0700);
    const System::Result gpgv = m_system.run(m_config.gpgv,
                                             {QStringLiteral("--homedir"), gnupgHome, QStringLiteral("--status-fd"),
                                              QStringLiteral("1"), QStringLiteral("--keyring"), m_config.keyring,
                                              signaturePath, manifestPath},
                                             kQuickMs);
    const ReleaseFormat::SignatureCheck signature = ReleaseFormat::checkGpgvStatus(
        gpgv.timedOut ? -1 : gpgv.exitCode, gpgv.out, m_config.trustedFingerprints);
    if (!signature.valid) {
        *error = QStringLiteral("signature %1: %2").arg(prefix, signature.problem);
        return false;
    }

    // 2. O manifesto assinado.
    QFile file(manifestPath);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("manifest %1: ilegível").arg(prefix);
        return false;
    }
    QString why;
    const std::optional<ReleaseManifest> manifest = ReleaseManifest::parse(file.read(ReleaseManifest::kMaxBytes + 1), &why);
    if (!manifest) {
        *error = QStringLiteral("manifest %1: %2").arg(prefix, why);
        return false;
    }
    const QString arch = architecture();
    if (manifest->packageVersion != expectedVersion || manifest->architecture != arch) {
        *error = QStringLiteral("manifest %1: é a %2 (%3), esperava a %4 (%5)")
                     .arg(prefix, manifest->packageVersion, manifest->architecture, expectedVersion, arch);
        return false;
    }

    // 3. O .deb é o do manifesto: tamanho e SHA-256.
    if (QFileInfo(debPath).size() != manifest->bytes || ReleaseFormat::sha256OfFile(debPath) != manifest->sha256) {
        *error = QStringLiteral("package %1: o arquivo não é o do manifesto").arg(prefix);
        return false;
    }

    // 4. E o que está dentro dele diz o mesmo.
    const System::Result fields = m_system.run(m_config.dpkgDeb,
                                               {QStringLiteral("--show"),
                                                QStringLiteral("--showformat=${Package}|${Version}|${Architecture}"),
                                                debPath},
                                               kQuickMs);
    const QString expected = QStringLiteral("surr|%1|%2").arg(expectedVersion, arch);
    if (fields.timedOut || fields.exitCode != 0 || QString::fromUtf8(fields.out).trimmed() != expected) {
        *error = QStringLiteral("package %1: os campos do pacote não conferem").arg(prefix);
        return false;
    }
    return true;
}

bool Transaction::installAndCheck(const QString &deb, const QString &expectedVersion, bool downgrade, QString *error)
{
    // --no-remove: se a instalação exigir remover qualquer pacote, o apt-get
    // desiste antes de começar. Configuração de outros pacotes fica a do usuário.
    QStringList args{QStringLiteral("-y"),
                     QStringLiteral("-q"),
                     QStringLiteral("--no-remove"),
                     QStringLiteral("-o"),
                     QStringLiteral("DPkg::Lock::Timeout=120"),
                     QStringLiteral("-o"),
                     QStringLiteral("Dpkg::Use-Pty=0"),
                     QStringLiteral("-o"),
                     QStringLiteral("Dpkg::Options::=--force-confdef"),
                     QStringLiteral("-o"),
                     QStringLiteral("Dpkg::Options::=--force-confold")};
    if (downgrade) {
        args << QStringLiteral("--allow-downgrades");
    }
    args << QStringLiteral("install") << deb;
    const System::Result apt = m_system.run(m_config.aptGet, args, kAptMs);
    if (apt.timedOut || apt.exitCode != 0) {
        *error = QStringLiteral("o apt-get falhou (saída %1): %2")
                     .arg(apt.timedOut ? QStringLiteral("prazo") : QString::number(apt.exitCode), tail(apt.err + apt.out));
        return false;
    }
    QString status;
    const QString version = installedVersion(&status);
    if (status != QLatin1String("ii") || version != expectedVersion) {
        *error = QStringLiteral("depois do apt-get, o dpkg diz %1 %2").arg(status, version);
        return false;
    }
    const System::Result verify = m_system.run(m_config.dpkg, {QStringLiteral("--verify"), QStringLiteral("surr")}, kVerifyMs);
    if (verify.timedOut || verify.exitCode != 0 || !verify.out.trimmed().isEmpty()) {
        *error = QStringLiteral("o dpkg --verify achou arquivos diferentes dos do pacote: %1").arg(tail(verify.out));
        return false;
    }
    return true;
}

bool Transaction::rollback(QJsonObject journal, const QString &reason, QString *error)
{
    const QString dir = journal.value(QLatin1String("dir")).toString();
    const QString from = journal.value(QLatin1String("from")).toString();
    journal.insert(QStringLiteral("state"), QStringLiteral("rolling-back"));
    journal.insert(QStringLiteral("reason"), reason);
    QString journalError;
    if (!writeJournal(journal, &journalError)) {
        log(journalError); // segue: voltar importa mais que anotar
    }
    log(QStringLiteral("voltando à %1 (%2)").arg(from, reason));

    // Uma queda no meio do apt-get deixa o dpkg pela metade, e aí nenhum
    // apt-get roda até alguém terminar a configuração pendente.
    const System::Result configure = m_system.run(m_config.dpkg, {QStringLiteral("--configure"), QStringLiteral("-a")}, kAptMs);
    if (configure.timedOut || configure.exitCode != 0) {
        log(QStringLiteral("dpkg --configure -a saiu com %1: %2").arg(configure.exitCode).arg(tail(configure.err)));
    }

    if (!verifyRollbackPackage(journal, error)) {
        return false;
    }
    // A instalação pode ter falhado antes de trocar qualquer arquivo: se a
    // anterior está inteira, não há o que reinstalar.
    QString status;
    const QString now = installedVersion(&status);
    const System::Result verify = m_system.run(m_config.dpkg, {QStringLiteral("--verify"), QStringLiteral("surr")}, kVerifyMs);
    const bool intact = status == QLatin1String("ii") && now == from && !verify.timedOut && verify.exitCode == 0
        && verify.out.trimmed().isEmpty();
    if (!intact && !installAndCheck(dir + QStringLiteral("/anterior.deb"), from, /*downgrade=*/true, error)) {
        return false;
    }
    removeJournalAndDir(dir);
    log(QStringLiteral("de volta à %1").arg(from));
    return true;
}

bool Transaction::verifyRollbackPackage(const QJsonObject &journal, QString *error)
{
    const QString dir = journal.value(QLatin1String("dir")).toString();
    const QString from = journal.value(QLatin1String("from")).toString();
    const QString expected = journal.value(QLatin1String("anteriorSha256")).toString();
    const QString deb = dir + QStringLiteral("/anterior.deb");
    // O .deb da volta foi conferido (assinatura, soma, campos) com a chave da
    // versão que estava instalada, e a soma foi para o diário do root. Conferir
    // de novo pela assinatura usaria o chaveiro que a versão nova instalou: uma
    // troca de chave travaria a volta, inclusive a do boot.
    if (expected.isEmpty()) {
        return verifyPair(dir, QStringLiteral("anterior"), from, error);
    }
    if (ReleaseFormat::sha256OfFile(deb) != expected) {
        *error = QStringLiteral("package anterior: o arquivo da volta mudou desde a conferência");
        return false;
    }
    const QString arch = architecture();
    const System::Result fields = m_system.run(m_config.dpkgDeb,
                                               {QStringLiteral("--show"),
                                                QStringLiteral("--showformat=${Package}|${Version}|${Architecture}"), deb},
                                               kQuickMs);
    if (fields.timedOut || fields.exitCode != 0
        || QString::fromUtf8(fields.out).trimmed() != QStringLiteral("surr|%1|%2").arg(from, arch)) {
        *error = QStringLiteral("package anterior: os campos do pacote da volta não conferem");
        return false;
    }
    return true;
}

int Transaction::failBeforeInstall(const QString &dir, const QString &code, const QString &message)
{
    log(message);
    removeJournalAndDir(dir);
    m_channel.send(QStringLiteral("error %1 %2").arg(code, message));
    return ExitUsage;
}

int Transaction::apply(const ApplyRequest &request)
{
    m_channel.send(QStringLiteral("surr-update-helper 1"));

    QString error;
    if (!prepareStateDir(&error)) {
        m_channel.send(QStringLiteral("error state-dir %1").arg(error));
        return ExitUsage;
    }
    // Uma atualização de cada vez, inclusive entre usuários.
    const int lock = ::open(QFile::encodeName(m_config.stateDir + QStringLiteral("/.trava")).constData(),
                            O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (lock < 0 || ::flock(lock, LOCK_EX | LOCK_NB) != 0) {
        if (lock >= 0) {
            ::close(lock);
        }
        m_channel.send(QStringLiteral("error busy outra atualização do surr está em andamento"));
        return ExitUsage;
    }
    struct Unlock {
        int fd;
        ~Unlock() { ::close(fd); }
    } unlock{lock};

    // Uma transação anterior que não terminou se desfaz antes de qualquer
    // coisa nova: duas pela metade não se misturam.
    if (QFileInfo::exists(m_config.stateDir + QLatin1Char('/') + journalName())) {
        log(QStringLiteral("há uma atualização pendente; desfazendo antes de começar"));
        if (recoverLocked() != ExitDone) {
            m_channel.send(QStringLiteral("error recovery-failed uma atualização anterior não se desfez"));
            return ExitRecoveryFailed;
        }
    }

    if (!ReleaseFormat::isValidVersion(request.from) || !ReleaseFormat::isValidVersion(request.to)
        || ReleaseFormat::compareVersions(request.to, request.from) <= 0) {
        m_channel.send(QStringLiteral("error invalid-request versões inválidas ou a nova não é maior"));
        return ExitUsage;
    }
    // O dpkg é quem instala: a ordem dele é a que vale.
    const System::Result newer = m_system.run(m_config.dpkg,
                                              {QStringLiteral("--compare-versions"), request.to, QStringLiteral("gt"),
                                               request.from},
                                              kQuickMs);
    if (newer.timedOut || newer.exitCode != 0) {
        m_channel.send(QStringLiteral("error invalid-request o dpkg não considera a %1 maior que a %2").arg(request.to, request.from));
        return ExitUsage;
    }
    QString status;
    const QString installed = installedVersion(&status);
    if (status != QLatin1String("ii") || installed != request.from) {
        m_channel.send(QStringLiteral("error not-installed a versão instalada é %1, não %2").arg(installed, request.from));
        return ExitUsage;
    }
    struct stat sourceStat {};
    if (!QDir::isAbsolutePath(request.sourceDir)
        || ::lstat(QFile::encodeName(request.sourceDir).constData(), &sourceStat) != 0 || !S_ISDIR(sourceStat.st_mode)
        || sourceStat.st_uid != request.owner) {
        m_channel.send(QStringLiteral("error source a pasta dos arquivos não é do usuário"));
        return ExitUsage;
    }

    const QString id = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-"))
        + QString::number(QRandomGenerator::global()->bounded(0x100000, 0x1000000), 16);
    const QString dir = m_config.stateDir + QLatin1Char('/') + id;
    if (::mkdir(QFile::encodeName(dir).constData(), 0755) != 0) {
        m_channel.send(QStringLiteral("error state-dir não deu para criar a pasta da transação"));
        return ExitUsage;
    }
    QJsonObject journal{{QStringLiteral("format"), kJournalFormat},
                        {QStringLiteral("id"), id},
                        {QStringLiteral("dir"), dir},
                        {QStringLiteral("from"), request.from},
                        {QStringLiteral("to"), request.to},
                        {QStringLiteral("state"), QStringLiteral("preparing")},
                        {QStringLiteral("started"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
    if (!writeJournal(journal, &error)) {
        return failBeforeInstall(dir, QStringLiteral("state-dir"), error);
    }
    if (crashHere(QStringLiteral("preparing"))) {
        return ExitSimulatedCrash;
    }
    m_channel.send(QStringLiteral("stage preparing"));

    for (const char *name : kSourceFiles) {
        const QString file = fileName(name);
        const qint64 limit = file.endsWith(QLatin1String(".deb")) ? ReleaseManifest::kMaxPackageBytes
            : file.endsWith(QLatin1String(".sig"))                 ? kMaxSignatureBytes
                                                                   : ReleaseManifest::kMaxBytes;
        if (!copyFromUser(request.sourceDir + QLatin1Char('/') + file, dir + QLatin1Char('/') + file, limit,
                          request.owner, &error)) {
            return failBeforeInstall(dir, QStringLiteral("source"), error);
        }
    }
    if (!verifyPair(dir, QStringLiteral("novo"), request.to, &error)
        || !verifyPair(dir, QStringLiteral("anterior"), request.from, &error)) {
        // O código (signature, manifest, package) é a primeira palavra.
        const QString code = error.section(QLatin1Char(' '), 0, 0);
        return failBeforeInstall(dir, code, error.section(QLatin1Char(' '), 1));
    }
    const System::Result simulate = m_system.run(m_config.aptGet,
                                                 {QStringLiteral("-s"), QStringLiteral("-q"), QStringLiteral("--no-remove"),
                                                  QStringLiteral("install"), dir + QStringLiteral("/novo.deb")},
                                                 kAptMs);
    if (simulate.timedOut || simulate.exitCode != 0) {
        return failBeforeInstall(dir, QStringLiteral("simulate"),
                                 QStringLiteral("o apt-get não consegue instalar a versão nova: %1").arg(tail(simulate.err + simulate.out)));
    }

    // A soma do .deb da volta, conferido agora com a chave da versão instalada.
    journal.insert(QStringLiteral("anteriorSha256"), ReleaseFormat::sha256OfFile(dir + QStringLiteral("/anterior.deb")));
    journal.insert(QStringLiteral("state"), QStringLiteral("prepared"));
    if (!writeJournal(journal, &error)) {
        return failBeforeInstall(dir, QStringLiteral("state-dir"), error);
    }
    if (crashHere(QStringLiteral("prepared"))) {
        return ExitSimulatedCrash;
    }
    m_channel.send(QStringLiteral("ready"));

    const std::optional<QString> go = m_channel.receive(m_config.commandTimeoutMs);
    if (!go || *go != QLatin1String("install")) {
        log(QStringLiteral("cancelado antes de instalar (%1)").arg(go ? *go : QStringLiteral("sem resposta")));
        removeJournalAndDir(dir);
        m_channel.send(QStringLiteral("done cancelled"));
        return ExitCancelled;
    }

    journal.insert(QStringLiteral("state"), QStringLiteral("installing"));
    if (!writeJournal(journal, &error)) {
        return failBeforeInstall(dir, QStringLiteral("state-dir"), error);
    }
    if (crashHere(QStringLiteral("installing"))) {
        return ExitSimulatedCrash;
    }
    m_channel.send(QStringLiteral("stage installing"));
    if (!installAndCheck(dir + QStringLiteral("/novo.deb"), request.to, /*downgrade=*/false, &error)) {
        log(error);
        if (crashHere(QStringLiteral("install-failed"))) {
            return ExitSimulatedCrash;
        }
        m_channel.send(QStringLiteral("stage rolling-back"));
        QString rollbackError;
        if (rollback(journal, QStringLiteral("install-failed"), &rollbackError)) {
            m_channel.send(QStringLiteral("done rolled-back install-failed"));
            return ExitRolledBack;
        }
        log(rollbackError);
        m_channel.send(QStringLiteral("error rollback-failed %1").arg(rollbackError));
        return ExitRollbackFailed;
    }

    journal.insert(QStringLiteral("state"), QStringLiteral("installed"));
    if (!writeJournal(journal, &error)) {
        log(error); // a volta abaixo regrava o estado
    }
    if (crashHere(QStringLiteral("installed"))) {
        return ExitSimulatedCrash;
    }
    m_channel.send(QStringLiteral("installed %1").arg(request.to));

    const std::optional<QString> verdict = m_channel.receive(m_config.commandTimeoutMs);
    if (verdict && *verdict == QLatin1String("commit")) {
        journal.insert(QStringLiteral("state"), QStringLiteral("committed"));
        if (!writeJournal(journal, &error)) {
            log(error);
        }
        if (crashHere(QStringLiteral("committed"))) {
            return ExitSimulatedCrash;
        }
        removeJournalAndDir(dir);
        log(QStringLiteral("atualizado de %1 para %2").arg(request.from, request.to));
        m_channel.send(QStringLiteral("done committed"));
        return ExitDone;
    }
    // Sem "commit" explícito, volta: o padrão é a versão que já funcionava.
    const QString reason = !verdict ? QStringLiteral("no-answer")
        : *verdict == QLatin1String("rollback") ? QStringLiteral("requested")
                                                : QStringLiteral("unexpected");
    m_channel.send(QStringLiteral("stage rolling-back"));
    QString rollbackError;
    if (rollback(journal, reason, &rollbackError)) {
        m_channel.send(QStringLiteral("done rolled-back %1").arg(reason));
        return ExitRolledBack;
    }
    log(rollbackError);
    m_channel.send(QStringLiteral("error rollback-failed %1").arg(rollbackError));
    return ExitRollbackFailed;
}

int Transaction::recover()
{
    QString error;
    if (!prepareStateDir(&error)) {
        log(error);
        return ExitRecoveryFailed;
    }
    const int lock = ::open(QFile::encodeName(m_config.stateDir + QStringLiteral("/.trava")).constData(),
                            O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (lock < 0 || ::flock(lock, LOCK_EX | LOCK_NB) != 0) {
        if (lock >= 0) {
            ::close(lock);
        }
        log(QStringLiteral("outra atualização do surr está em andamento"));
        return ExitRecoveryFailed;
    }
    const int result = recoverLocked();
    ::close(lock);
    return result;
}

int Transaction::recoverLocked()
{
    if (!QFileInfo::exists(m_config.stateDir + QLatin1Char('/') + journalName())) {
        return ExitDone;
    }
    QString error;
    const std::optional<QJsonObject> journal = readJournal(&error);
    if (!journal) {
        // Sem saber o que estava em andamento, mexer seria adivinhar: o diário
        // fica para alguém olhar.
        log(error);
        return ExitRecoveryFailed;
    }
    const QString state = journal->value(QLatin1String("state")).toString();
    const QString dir = journal->value(QLatin1String("dir")).toString();
    if (state == QLatin1String("preparing") || state == QLatin1String("prepared")
        || state == QLatin1String("committed")) {
        // Nada instalado (ou já confirmado): só a limpeza.
        removeJournalAndDir(dir);
        log(QStringLiteral("transação %1 (%2) encerrada sem mexer no pacote").arg(journal->value(QLatin1String("id")).toString(), state));
        return ExitDone;
    }
    if (state == QLatin1String("installing") || state == QLatin1String("installed")
        || state == QLatin1String("rolling-back")) {
        // Se o pacote agora não é nem a origem nem o destino (removido, ou outra
        // versão instalada à mão depois de uma volta que falhou), alguém já
        // resolveu: voltar desfaria a escolha dessa pessoa (achado da revisão).
        QString status;
        const QString now = installedVersion(&status);
        const QString from = journal->value(QLatin1String("from")).toString();
        const QString to = journal->value(QLatin1String("to")).toString();
        if (now.isEmpty() || (status == QLatin1String("ii") && now != from && now != to)) {
            log(QStringLiteral("o pacote instalado agora é \"%1\", nem a %2 nem a %3: o diário é abandonado")
                    .arg(now, from, to));
            removeJournalAndDir(dir);
            return ExitDone;
        }
        const QString reason = state == QLatin1String("rolling-back")
            ? journal->value(QLatin1String("reason")).toString()
            : QStringLiteral("interrupted");
        if (rollback(*journal, reason, &error)) {
            return ExitDone;
        }
        log(QStringLiteral("a volta falhou: %1").arg(error));
        return ExitRollbackFailed;
    }
    log(QStringLiteral("estado desconhecido no diário: %1").arg(state));
    return ExitRecoveryFailed;
}

} // namespace surr::helper
