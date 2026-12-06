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

/// The order of a character in dpkg's algorithm (`order` in lib/dpkg/version.c):
/// a digit is 0, a letter is its code, the tilde comes before everything (even
/// the end) and the other signs come after the letters.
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

/// dpkg's `verrevcmp`: alternates non-digit stretches (by the order above) and
/// numeric stretches (by value, ignoring leading zeros). The QByteArray ends in
/// '\0', like the C strings the original walks.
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

/// Like dpkg's `parseversion`: the epoch goes up to the first ':', the revision
/// starts after the last '-'.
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
        return fail(QStringLiteral("manifest too large"));
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return fail(QStringLiteral("the manifest is not a JSON object"));
    }
    const QJsonObject root = doc.object();
    const QJsonValue format = root.value(QLatin1String("format"));
    if (!format.isDouble() || format.toDouble() != kFormat) {
        return fail(QStringLiteral("unknown manifest format"));
    }

    ReleaseManifest m;
    m.version = root.value(QLatin1String("version")).toString();
    // The tilde only appears in test packages (0.9.0~teste1 sorts before 0.9.0).
    static const QRegularExpression appVersion(QStringLiteral("^[0-9]+\\.[0-9]+\\.[0-9]+(?:~[0-9A-Za-z.]+)?$"));
    if (!appVersion.match(m.version).hasMatch()) {
        return fail(QStringLiteral("invalid version in the manifest"));
    }

    const QJsonValue packageValue = root.value(QLatin1String("package"));
    if (!packageValue.isObject()) {
        return fail(QStringLiteral("the manifest does not describe the package"));
    }
    const QJsonObject package = packageValue.toObject();
    m.packageFile = package.value(QLatin1String("file")).toString();
    m.packageVersion = package.value(QLatin1String("version")).toString();
    m.architecture = package.value(QLatin1String("architecture")).toString();
    m.sha256 = package.value(QLatin1String("sha256")).toString();

    static const QRegularExpression revision(QStringLiteral("^-[0-9]+$"));
    if (!m.packageVersion.startsWith(m.version)
        || !revision.match(m.packageVersion.mid(m.version.size())).hasMatch()) {
        return fail(QStringLiteral("the package version does not match the application version"));
    }
    static const QRegularExpression architecture(QStringLiteral("^[a-z0-9]+$"));
    if (!architecture.match(m.architecture).hasMatch()) {
        return fail(QStringLiteral("invalid architecture in the manifest"));
    }
    if (m.packageFile != QStringLiteral("surr_%1_%2.deb").arg(m.packageVersion, m.architecture)) {
        return fail(QStringLiteral("the package name does not match the version"));
    }
    static const QRegularExpression hex64(QStringLiteral("^[0-9a-f]{64}$"));
    if (!hex64.match(m.sha256).hasMatch()) {
        return fail(QStringLiteral("invalid SHA-256 in the manifest"));
    }
    const QJsonValue bytes = package.value(QLatin1String("bytes"));
    const double b = bytes.toDouble(-1);
    if (!bytes.isDouble() || b < 1 || b > double(kMaxPackageBytes) || b != std::floor(b)) {
        return fail(QStringLiteral("invalid size in the manifest"));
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
    // Narrower than Debian's policy (no hyphen in the upstream version): it is
    // what surr publishes and what dpkg gives back for it.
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
    // v4 (40 digits) and v5 (64).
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
        // Any signature that does not check out, from an expired or revoked
        // key, or that gpgv could not read, brings down the whole file.
        if (keyword == "BADSIG" || keyword == "ERRSIG" || keyword == "EXPSIG" || keyword == "EXPKEYSIG"
            || keyword == "REVKEYSIG" || keyword == "NO_PUBKEY" || keyword == "NODATA"
            || keyword == "BADARMOR") {
            if (bad.isEmpty()) {
                bad = QString::fromLatin1(keyword);
            }
        } else if (keyword == "VALIDSIG" && fields.size() >= 2) {
            // VALIDSIG <signing key> <date> <timestamp> <expiry> <version>
            // <reserved> <algorithm> <hash> <class> [<primary key>]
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
        result.problem = QStringLiteral("gpgv rejected the signature (exit code %1%2)")
                             .arg(exitCode)
                             .arg(bad.isEmpty() ? QString() : QStringLiteral(", ") + bad);
    } else if (!bad.isEmpty()) {
        result.problem = QStringLiteral("invalid signature (%1)").arg(bad);
    } else if (trustedSigner.isEmpty()) {
        result.problem = otherSigner.isEmpty() ? QStringLiteral("no valid signature")
                                               : QStringLiteral("signed by a key surr does not recognize");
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
