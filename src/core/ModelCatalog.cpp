#include "ModelCatalog.h"

#include <KLocalizedString>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

// A static library's resource does not register itself: without this, the
// embedded catalog disappears when linking surr_core (measured in the test:
// "catalog empty or unreadable"). It stays outside the namespace, as Qt
// requires.
static void initCatalogResource()
{
    Q_INIT_RESOURCE(catalog);
}

namespace surr {

namespace {
/// The hosts Hugging Face redirects large files to (measured on 2026-11-30:
/// `us.aws.cdn.hf.co`). A subdomain counts.
const QStringList kDefaultHosts{QStringLiteral("huggingface.co"), QStringLiteral("hf.co")};
} // namespace

namespace {
QUrl resolveUrl(const QString &repository, const QString &revision, const QString &file)
{
    return QUrl(QStringLiteral("https://huggingface.co/%1/resolve/%2/%3").arg(repository, revision, file));
}
} // namespace

QUrl ModelEntry::url() const { return resolveUrl(repository, revision, file); }

QUrl PostProcessModelEntry::url() const { return resolveUrl(repository, revision, file); }

QString translateCatalogText(const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    // The catalog texts are English source strings kept in JSON; i18n() looks
    // them up in the gettext catalogs at call time.
    return i18n(text.toUtf8().constData());
}

QString ModelEntry::displayName() const { return translateCatalogText(name); }
QString ModelEntry::displayDescription() const { return translateCatalogText(description); }
QString ModelEntry::displayAttribution() const { return translateCatalogText(attribution); }

QString PostProcessModelEntry::displayName() const { return translateCatalogText(name); }
QString PostProcessModelEntry::displayDescription() const { return translateCatalogText(description); }
QString PostProcessModelEntry::displayAttribution() const { return translateCatalogText(attribution); }

QString ModelCatalog::displayBenchNote() const { return translateCatalogText(m_benchNote); }

ModelCatalog ModelCatalog::builtin()
{
    initCatalogResource();
    return fromFile(QStringLiteral(":/surr/catalog/models.json"));
}

ModelCatalog ModelCatalog::fromFile(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("could not read the catalog");
        }
        return {};
    }
    return fromJson(f.readAll(), error);
}

ModelCatalog ModelCatalog::fromJson(const QByteArray &json, QString *error)
{
    ModelCatalog c;
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &perr);
    if (!doc.isObject()) {
        if (error) {
            *error = perr.errorString();
        }
        return c;
    }
    const QJsonObject root = doc.object();
    for (const auto &h : root.value(QStringLiteral("hosts")).toArray()) {
        c.m_hosts << h.toString();
    }
    for (const QString &h : kDefaultHosts) {
        if (!c.m_hosts.contains(h)) {
            c.m_hosts << h;
        }
    }
    c.m_benchNote = root.value(QStringLiteral("benchNote")).toString();
    for (const auto &v : root.value(QStringLiteral("models")).toArray()) {
        const QJsonObject o = v.toObject();
        ModelEntry e;
        e.id = o.value(QStringLiteral("id")).toString();
        e.name = o.value(QStringLiteral("name")).toString();
        e.description = o.value(QStringLiteral("description")).toString();
        e.family = o.value(QStringLiteral("family")).toString();
        e.parameters = o.value(QStringLiteral("parameters")).toString();
        e.repository = o.value(QStringLiteral("repository")).toString();
        e.revision = o.value(QStringLiteral("revision")).toString();
        e.file = o.value(QStringLiteral("file")).toString();
        e.bytes = o.value(QStringLiteral("bytes")).toInteger();
        e.sha256 = o.value(QStringLiteral("sha256")).toString();
        e.license = o.value(QStringLiteral("license")).toString();
        e.licenseUrl = o.value(QStringLiteral("licenseUrl")).toString();
        e.attribution = o.value(QStringLiteral("attribution")).toString();
        for (const auto &l : o.value(QStringLiteral("languages")).toArray()) {
            e.languages << l.toString();
        }
        e.minEngine = o.value(QStringLiteral("minEngine")).toString();
        e.isDefault = o.value(QStringLiteral("default")).toBool();
        e.recommendedCpu = o.value(QStringLiteral("recommendedCpu")).toBool();
        e.benchWer = o.value(QStringLiteral("benchWer")).toObject();
        c.m_models.append(e);
    }
    for (const auto &v : root.value(QStringLiteral("postProcessModels")).toArray()) {
        const QJsonObject o = v.toObject();
        PostProcessModelEntry e;
        e.id = o.value(QStringLiteral("id")).toString();
        e.name = o.value(QStringLiteral("name")).toString();
        e.description = o.value(QStringLiteral("description")).toString();
        e.ollamaName = o.value(QStringLiteral("ollamaName")).toString();
        e.repository = o.value(QStringLiteral("repository")).toString();
        e.revision = o.value(QStringLiteral("revision")).toString();
        e.file = o.value(QStringLiteral("file")).toString();
        e.bytes = o.value(QStringLiteral("bytes")).toInteger();
        e.sha256 = o.value(QStringLiteral("sha256")).toString();
        e.license = o.value(QStringLiteral("license")).toString();
        e.licenseUrl = o.value(QStringLiteral("licenseUrl")).toString();
        e.attribution = o.value(QStringLiteral("attribution")).toString();
        const QJsonObject ollama = o.value(QStringLiteral("ollama")).toObject();
        e.renderer = ollama.value(QStringLiteral("renderer")).toString();
        e.parser = ollama.value(QStringLiteral("parser")).toString();
        e.parameters = ollama.value(QStringLiteral("parameters")).toObject();
        c.m_postProcess.append(e);
    }
    return c;
}

const PostProcessModelEntry *ModelCatalog::findPostProcessModel(const QString &id) const
{
    for (const PostProcessModelEntry &e : m_postProcess) {
        if (e.id == id) {
            return &e;
        }
    }
    return nullptr;
}

const ModelEntry *ModelCatalog::find(const QString &id) const
{
    for (const ModelEntry &e : m_models) {
        if (e.id == id) {
            return &e;
        }
    }
    return nullptr;
}

const ModelEntry *ModelCatalog::defaultModel() const
{
    for (const ModelEntry &e : m_models) {
        if (e.isDefault) {
            return &e;
        }
    }
    return m_models.isEmpty() ? nullptr : &m_models.first();
}

bool ModelCatalog::hostAllowed(const QString &host, const QStringList &allowed)
{
    const QString h = host.toLower();
    for (const QString &a : allowed) {
        if (h == a || h.endsWith(QLatin1Char('.') + a)) {
            return true;
        }
    }
    return false;
}

bool ModelCatalog::safeFileName(const QString &name)
{
    return safeFileName(name, QStringLiteral(".gguf"));
}

bool ModelCatalog::safeFileName(const QString &name, const QString &suffix)
{
    return !name.isEmpty() && !name.contains(QLatin1Char('/')) && !name.contains(QLatin1Char('\\'))
        && !name.contains(QLatin1String("..")) && !name.startsWith(QLatin1Char('.'))
        && !suffix.isEmpty() && name.endsWith(suffix);
}

QStringList ModelCatalog::validate() const
{
    QStringList problems;
    if (m_models.isEmpty()) {
        problems << QStringLiteral("catalog empty or unreadable");
    }
    static const QRegularExpression hex40(QStringLiteral("^[0-9a-f]{40}$"));
    static const QRegularExpression hex64(QStringLiteral("^[0-9a-f]{64}$"));
    static const QRegularExpression repo(QStringLiteral("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$"));
    // The same rules for every file surr downloads, speech or text.
    auto checkFile = [&](const QString &who, const QString &repository, const QString &revision,
                         const QString &sha256, qint64 bytes, const QString &file, const QString &license,
                         const QUrl &u) {
        if (!repo.match(repository).hasMatch()) {
            problems << QStringLiteral("%1: invalid repository").arg(who);
        }
        if (!hex40.match(revision).hasMatch()) {
            problems << QStringLiteral("%1: revision is not a pinned 40-hex commit").arg(who);
        }
        if (!hex64.match(sha256).hasMatch()) {
            problems << QStringLiteral("%1: malformed SHA-256").arg(who);
        }
        if (bytes <= 0) {
            problems << QStringLiteral("%1: missing size").arg(who);
        }
        if (!safeFileName(file)) {
            problems << QStringLiteral("%1: unsafe file name").arg(who);
        }
        if (license.isEmpty()) {
            problems << QStringLiteral("%1: missing license").arg(who);
        }
        if (u.scheme() != QLatin1String("https") || !hostAllowed(u.host(), m_hosts)) {
            problems << QStringLiteral("%1: address not HTTPS or not on an allowed host").arg(who);
        }
    };
    QStringList ids;
    int defaults = 0;
    for (const ModelEntry &e : m_models) {
        const QString who = e.id.isEmpty() ? QStringLiteral("(no id)") : e.id;
        if (e.id.isEmpty() || ids.contains(e.id)) {
            problems << QStringLiteral("%1: empty or repeated id").arg(who);
        }
        ids << e.id;
        defaults += e.isDefault ? 1 : 0;
        checkFile(who, e.repository, e.revision, e.sha256, e.bytes, e.file, e.license, e.url());
    }
    // The name Ollama accepts (`name:tag`, lowercase) and a recipe that may
    // only hold simple words: it goes whole to /api/create. Exact anchors:
    // with ^…$, a trailing "\n" would pass.
    static const QRegularExpression ollamaName(QRegularExpression::anchoredPattern(
        QStringLiteral("[a-z0-9][a-z0-9._-]*(:[a-z0-9][a-z0-9._-]*)?")));
    static const QRegularExpression word(QRegularExpression::anchoredPattern(QStringLiteral("[a-z0-9._-]*")));
    QStringList postIds;
    for (const PostProcessModelEntry &e : m_postProcess) {
        const QString who = e.id.isEmpty() ? QStringLiteral("(no id)") : e.id;
        if (e.id.isEmpty() || postIds.contains(e.id)) {
            problems << QStringLiteral("%1: empty or repeated id").arg(who);
        }
        postIds << e.id;
        if (!ollamaName.match(e.ollamaName).hasMatch()) {
            problems << QStringLiteral("%1: invalid Ollama name").arg(who);
        }
        if (!word.match(e.renderer).hasMatch() || !word.match(e.parser).hasMatch()) {
            problems << QStringLiteral("%1: invalid renderer or parser").arg(who);
        }
        checkFile(who, e.repository, e.revision, e.sha256, e.bytes, e.file, e.license, e.url());
    }
    for (const QString &h : m_hosts) {
        if (h.contains(QLatin1Char('/')) || h.contains(QLatin1Char(':')) || h.isEmpty()) {
            problems << QStringLiteral("malformed allowed host: %1").arg(h);
        }
    }
    if (defaults != 1) {
        problems << QStringLiteral("the catalog needs exactly one default model");
    }
    return problems;
}

} // namespace surr
