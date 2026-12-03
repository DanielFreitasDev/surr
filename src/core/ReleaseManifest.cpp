#include "ReleaseManifest.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

#include <cmath>

namespace surr {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

/// A ordem de um caractere no algoritmo do dpkg (`order` em lib/dpkg/version.c):
/// dígito vale 0, letra vale o código, til vem antes de tudo (até do fim) e os
/// outros sinais vêm depois das letras.
int order(char c)
{
    if (isDigit(c)) {
        return 0;
    }
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
        return c;
    }
    if (c == '~') {
        return -1;
    }
    if (c) {
        return c + 256;
    }
    return 0;
}

/// `verrevcmp` do dpkg: alterna trechos sem dígito (pela ordem acima) e trechos
/// numéricos (pelo valor, ignorando zeros à esquerda). O QByteArray termina em
/// '\0', como as strings de C que o original percorre.
int compareFragment(const QByteArray &left, const QByteArray &right)
{
    const char *a = left.constData();
    const char *b = right.constData();
    while (*a || *b) {
        int firstDiff = 0;
        while ((*a && !isDigit(*a)) || (*b && !isDigit(*b))) {
            const int ac = order(*a);
            const int bc = order(*b);
            if (ac != bc) {
                return ac - bc;
            }
            ++a;
            ++b;
        }
        while (*a == '0') {
            ++a;
        }
        while (*b == '0') {
            ++b;
        }
        while (isDigit(*a) && isDigit(*b)) {
            if (!firstDiff) {
                firstDiff = *a - *b;
            }
            ++a;
            ++b;
        }
        if (isDigit(*a)) {
            return 1;
        }
        if (isDigit(*b)) {
            return -1;
        }
        if (firstDiff) {
            return firstDiff;
        }
    }
    return 0;
}

struct VersionParts {
    qint64 epoch = 0;
    QByteArray upstream;
    QByteArray revision;
};

/// Como o `parseversion` do dpkg: a época vai até o primeiro ':', a revisão
/// começa depois do último '-'.
VersionParts split(const QString &version)
{
    QByteArray s = version.trimmed().toLatin1();
    VersionParts p;
    const qsizetype colon = s.indexOf(':');
    if (colon >= 0) {
        p.epoch = s.left(colon).toLongLong();
        s = s.mid(colon + 1);
    }
    const qsizetype hyphen = s.lastIndexOf('-');
    if (hyphen >= 0) {
        p.upstream = s.left(hyphen);
        p.revision = s.mid(hyphen + 1);
    } else {
        p.upstream = s;
    }
    return p;
}

} // namespace

std::optional<ReleaseManifest> ReleaseManifest::parse(const QByteArray &json, QString *error)
{
    auto fail = [error](const QString &why) -> std::optional<ReleaseManifest> {
        if (error) {
            *error = why;
        }
        return std::nullopt;
    };
    if (json.size() > kMaxBytes) {
        return fail(QStringLiteral("manifesto grande demais"));
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return fail(QStringLiteral("o manifesto não é um objeto JSON"));
    }
    const QJsonObject root = doc.object();
    const QJsonValue format = root.value(QLatin1String("format"));
    if (!format.isDouble() || format.toDouble() != kFormat) {
        return fail(QStringLiteral("formato de manifesto desconhecido"));
    }

    ReleaseManifest m;
    m.version = root.value(QLatin1String("version")).toString();
    // O til só aparece nos pacotes de teste (0.9.0~teste1 ordena antes da 0.9.0).
    static const QRegularExpression appVersion(QStringLiteral("^[0-9]+\\.[0-9]+\\.[0-9]+(?:~[0-9A-Za-z.]+)?$"));
    if (!appVersion.match(m.version).hasMatch()) {
        return fail(QStringLiteral("versão inválida no manifesto"));
    }

    const QJsonValue packageValue = root.value(QLatin1String("package"));
    if (!packageValue.isObject()) {
        return fail(QStringLiteral("o manifesto não descreve o pacote"));
    }
    const QJsonObject package = packageValue.toObject();
    m.packageFile = package.value(QLatin1String("file")).toString();
    m.packageVersion = package.value(QLatin1String("version")).toString();
    m.architecture = package.value(QLatin1String("architecture")).toString();
    m.sha256 = package.value(QLatin1String("sha256")).toString();

    static const QRegularExpression revision(QStringLiteral("^-[0-9]+$"));
    if (!m.packageVersion.startsWith(m.version)
        || !revision.match(m.packageVersion.mid(m.version.size())).hasMatch()) {
        return fail(QStringLiteral("a versão do pacote não corresponde à do aplicativo"));
    }
    static const QRegularExpression architecture(QStringLiteral("^[a-z0-9]+$"));
    if (!architecture.match(m.architecture).hasMatch()) {
        return fail(QStringLiteral("arquitetura inválida no manifesto"));
    }
    if (m.packageFile != QStringLiteral("surr_%1_%2.deb").arg(m.packageVersion, m.architecture)) {
        return fail(QStringLiteral("o nome do pacote não corresponde à versão"));
    }
    static const QRegularExpression hex64(QStringLiteral("^[0-9a-f]{64}$"));
    if (!hex64.match(m.sha256).hasMatch()) {
        return fail(QStringLiteral("SHA-256 inválido no manifesto"));
    }
    const QJsonValue bytes = package.value(QLatin1String("bytes"));
    const double b = bytes.toDouble(-1);
    if (!bytes.isDouble() || b < 1 || b > double(kMaxPackageBytes) || b != std::floor(b)) {
        return fail(QStringLiteral("tamanho inválido no manifesto"));
    }
    m.bytes = qint64(b);
    if (error) {
        error->clear();
    }
    return m;
}

namespace ReleaseFormat {

int compareVersions(const QString &a, const QString &b)
{
    const VersionParts pa = split(a);
    const VersionParts pb = split(b);
    if (pa.epoch != pb.epoch) {
        return pa.epoch < pb.epoch ? -1 : 1;
    }
    if (const int r = compareFragment(pa.upstream, pb.upstream)) {
        return r;
    }
    return compareFragment(pa.revision, pb.revision);
}

bool isValidVersion(const QString &version)
{
    // Mais estreito que a política do Debian (sem hífen na versão do autor):
    // é o que o surr publica e o que o dpkg devolve para ele.
    static const QRegularExpression re(
        QStringLiteral("^(?:[0-9]+:)?[0-9][A-Za-z0-9.+~]*(?:-[A-Za-z0-9.+~]+)?$"));
    return re.match(version).hasMatch();
}

QString upstreamVersion(const QString &debianVersion)
{
    QString s = debianVersion.trimmed();
    const qsizetype colon = s.indexOf(QLatin1Char(':'));
    if (colon >= 0) {
        s = s.mid(colon + 1);
    }
    const qsizetype hyphen = s.lastIndexOf(QLatin1Char('-'));
    return hyphen >= 0 ? s.left(hyphen) : s;
}

QString normalizeFingerprint(const QString &fingerprint)
{
    QString f = fingerprint;
    f.remove(QLatin1Char(' '));
    f = f.toUpper();
    // v4 (40 dígitos) e v5 (64).
    static const QRegularExpression re(QStringLiteral("^(?:[0-9A-F]{40}|[0-9A-F]{64})$"));
    return re.match(f).hasMatch() ? f : QString();
}

SignatureCheck checkGpgvStatus(int exitCode, const QByteArray &status, const QStringList &trustedFingerprints)
{
    QStringList trusted;
    for (const QString &t : trustedFingerprints) {
        const QString n = normalizeFingerprint(t);
        if (!n.isEmpty()) {
            trusted << n;
        }
    }

    SignatureCheck result;
    QString trustedSigner;
    QString otherSigner;
    QString bad;
    for (const QByteArray &raw : status.split('\n')) {
        const QByteArray line = raw.trimmed();
        if (!line.startsWith("[GNUPG:] ")) {
            continue;
        }
        const QList<QByteArray> fields = line.mid(9).split(' ');
        const QByteArray &keyword = fields.first();
        // Qualquer assinatura que não confere, de chave vencida ou revogada, ou
        // que o gpgv não conseguiu ler derruba o arquivo inteiro.
        if (keyword == "BADSIG" || keyword == "ERRSIG" || keyword == "EXPSIG" || keyword == "EXPKEYSIG"
            || keyword == "REVKEYSIG" || keyword == "NO_PUBKEY" || keyword == "NODATA"
            || keyword == "BADARMOR") {
            if (bad.isEmpty()) {
                bad = QString::fromLatin1(keyword);
            }
        } else if (keyword == "VALIDSIG" && fields.size() >= 2) {
            // VALIDSIG <chave que assinou> <data> <instante> <validade> <versão>
            // <reservado> <algoritmo> <hash> <classe> [<chave primária>]
            const QString signer = normalizeFingerprint(QString::fromLatin1(fields.at(1)));
            const QString primary =
                fields.size() >= 11 ? normalizeFingerprint(QString::fromLatin1(fields.at(10))) : QString();
            if (!primary.isEmpty() && trusted.contains(primary)) {
                trustedSigner = primary;
            } else if (!signer.isEmpty() && trusted.contains(signer)) {
                trustedSigner = signer;
            } else {
                otherSigner = primary.isEmpty() ? signer : primary;
            }
        }
    }

    if (exitCode != 0) {
        result.problem = QStringLiteral("o gpgv recusou a assinatura (saída %1%2)")
                             .arg(exitCode)
                             .arg(bad.isEmpty() ? QString() : QStringLiteral(", ") + bad);
    } else if (!bad.isEmpty()) {
        result.problem = QStringLiteral("assinatura inválida (%1)").arg(bad);
    } else if (trustedSigner.isEmpty()) {
        result.problem = otherSigner.isEmpty() ? QStringLiteral("nenhuma assinatura válida")
                                               : QStringLiteral("assinado por uma chave que o surr não reconhece");
        result.fingerprint = otherSigner;
    } else {
        result.valid = true;
        result.fingerprint = trustedSigner;
    }
    return result;
}

QString sha256OfFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)) {
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}

} // namespace ReleaseFormat

} // namespace surr
