#include "ModelCatalog.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

// Recurso de biblioteca estática não se registra sozinho: sem isto o
// catálogo embutido some ao linkar o surr_core (medido no teste: "catálogo
// vazio ou ilegível"). Fica fora do namespace, como o Qt exige.
static void initCatalogResource()
{
    Q_INIT_RESOURCE(catalog);
}

namespace surr {

namespace {
/// Os hosts para onde o Hugging Face redireciona os arquivos grandes
/// (medido em 2026-11-30: `us.aws.cdn.hf.co`). Subdomínio vale.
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
            *error = QStringLiteral("não foi possível ler o catálogo");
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
        problems << QStringLiteral("catálogo vazio ou ilegível");
    }
    static const QRegularExpression hex40(QStringLiteral("^[0-9a-f]{40}$"));
    static const QRegularExpression hex64(QStringLiteral("^[0-9a-f]{64}$"));
    static const QRegularExpression repo(QStringLiteral("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$"));
    // As mesmas regras para todo arquivo que o surr baixa, de voz ou de texto.
    auto checkFile = [&](const QString &who, const QString &repository, const QString &revision,
                         const QString &sha256, qint64 bytes, const QString &file, const QString &license,
                         const QUrl &u) {
        if (!repo.match(repository).hasMatch()) {
            problems << QStringLiteral("%1: repositório inválido").arg(who);
        }
        if (!hex40.match(revision).hasMatch()) {
            problems << QStringLiteral("%1: revisão não é um commit fixo de 40 hex").arg(who);
        }
        if (!hex64.match(sha256).hasMatch()) {
            problems << QStringLiteral("%1: SHA-256 malformado").arg(who);
        }
        if (bytes <= 0) {
            problems << QStringLiteral("%1: tamanho ausente").arg(who);
        }
        if (!safeFileName(file)) {
            problems << QStringLiteral("%1: nome de arquivo inseguro").arg(who);
        }
        if (license.isEmpty()) {
            problems << QStringLiteral("%1: licença ausente").arg(who);
        }
        if (u.scheme() != QLatin1String("https") || !hostAllowed(u.host(), m_hosts)) {
            problems << QStringLiteral("%1: endereço fora de HTTPS ou de host permitido").arg(who);
        }
    };
    QStringList ids;
    int defaults = 0;
    for (const ModelEntry &e : m_models) {
        const QString who = e.id.isEmpty() ? QStringLiteral("(sem id)") : e.id;
        if (e.id.isEmpty() || ids.contains(e.id)) {
            problems << QStringLiteral("%1: id vazio ou repetido").arg(who);
        }
        ids << e.id;
        defaults += e.isDefault ? 1 : 0;
        checkFile(who, e.repository, e.revision, e.sha256, e.bytes, e.file, e.license, e.url());
    }
    // O nome que o Ollama aceita (`nome:etiqueta`, minúsculas) e uma receita
    // que só pode ter palavras simples: ela vai inteira para o /api/create.
    // Âncoras exatas: com ^…$, um "\n" no fim passaria.
    static const QRegularExpression ollamaName(QRegularExpression::anchoredPattern(
        QStringLiteral("[a-z0-9][a-z0-9._-]*(:[a-z0-9][a-z0-9._-]*)?")));
    static const QRegularExpression word(QRegularExpression::anchoredPattern(QStringLiteral("[a-z0-9._-]*")));
    QStringList postIds;
    for (const PostProcessModelEntry &e : m_postProcess) {
        const QString who = e.id.isEmpty() ? QStringLiteral("(sem id)") : e.id;
        if (e.id.isEmpty() || postIds.contains(e.id)) {
            problems << QStringLiteral("%1: id vazio ou repetido").arg(who);
        }
        postIds << e.id;
        if (!ollamaName.match(e.ollamaName).hasMatch()) {
            problems << QStringLiteral("%1: nome no Ollama inválido").arg(who);
        }
        if (!word.match(e.renderer).hasMatch() || !word.match(e.parser).hasMatch()) {
            problems << QStringLiteral("%1: renderer ou parser inválido").arg(who);
        }
        checkFile(who, e.repository, e.revision, e.sha256, e.bytes, e.file, e.license, e.url());
    }
    for (const QString &h : m_hosts) {
        if (h.contains(QLatin1Char('/')) || h.contains(QLatin1Char(':')) || h.isEmpty()) {
            problems << QStringLiteral("host permitido malformado: %1").arg(h);
        }
    }
    if (defaults != 1) {
        problems << QStringLiteral("o catálogo precisa de exatamente um modelo padrão");
    }
    return problems;
}

} // namespace surr
