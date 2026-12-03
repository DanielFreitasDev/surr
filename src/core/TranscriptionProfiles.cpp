#include "TranscriptionProfiles.h"

#include "SurrDebug.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

// Recurso de biblioteca estática não se registra sozinho (ver ModelCatalog):
// sem isto o catálogo some ao linkar o surr_core. Registrar duas vezes o mesmo
// recurso é inofensivo: o Qt conta a referência.
static void initTranscriptionCatalog()
{
    Q_INIT_RESOURCE(catalog);
}

namespace surr {

namespace {

using Profile = TranscriptionProfile;

bool parseVocabulary(const QString &text, Profile::Vocabulary *style, QString *field)
{
    if (text.isEmpty()) {
        *style = Profile::Vocabulary::None;
        field->clear();
    } else if (text == QLatin1String("prompt")) {
        *style = Profile::Vocabulary::Prompt;
        *field = text;
    } else if (text == QLatin1String("hotwords")) {
        *style = Profile::Vocabulary::Hotwords;
        *field = text;
    } else if (text.startsWith(QLatin1String("list:")) && text.size() > 5) {
        *style = Profile::Vocabulary::TermList;
        *field = text.mid(5);
    } else {
        return false;
    }
    return true;
}

QList<QPair<QString, QString>> pairsOf(const QJsonObject &object)
{
    QList<QPair<QString, QString>> out;
    for (auto it = object.begin(); it != object.end(); ++it) {
        out.append({it.key(), it.value().toString()});
    }
    return out;
}

/// Lê uma entrada. Devolve o motivo do erro, ou vazio.
QString parseProvider(const QJsonObject &o, Profile *p)
{
    static const QRegularExpression idPattern(QStringLiteral("^[a-z0-9-]+$"));
    static const QRegularExpression datePattern(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));

    p->id = o.value(QStringLiteral("id")).toString();
    if (!idPattern.match(p->id).hasMatch()) {
        return QStringLiteral("id inválido");
    }
    p->name = o.value(QStringLiteral("name")).toString();
    if (p->name.isEmpty()) {
        return QStringLiteral("sem nome");
    }
    p->description = o.value(QStringLiteral("description")).toString();
    p->privacy = o.value(QStringLiteral("privacy")).toString();
    p->vocabularyNote = o.value(QStringLiteral("vocabularyNote")).toString();

    const QString dialect = o.value(QStringLiteral("dialect")).toString();
    if (dialect == QLatin1String("multipart")) {
        p->dialect = Profile::Dialect::Multipart;
    } else if (dialect == QLatin1String("deepgram")) {
        p->dialect = Profile::Dialect::Deepgram;
    } else {
        return QStringLiteral("dialeto desconhecido: %1").arg(dialect);
    }

    p->custom = o.value(QStringLiteral("custom")).toBool(false);
    p->needsKey = o.value(QStringLiteral("needsKey")).toBool(true);
    p->baseUrl = o.value(QStringLiteral("baseUrl")).toString();
    if (p->custom) {
        if (!p->baseUrl.isEmpty()) {
            return QStringLiteral("personalizado com endereço fixo");
        }
    } else {
        // Chave de API só viaja cifrada: endereço fixo do catálogo é https.
        const QUrl url(p->baseUrl);
        if (!url.isValid() || url.scheme() != QLatin1String("https") || url.host().isEmpty()) {
            return QStringLiteral("endereço sem https");
        }
    }
    p->path = o.value(QStringLiteral("path")).toString();
    if (!p->path.startsWith(QLatin1Char('/'))) {
        return QStringLiteral("caminho inválido");
    }

    const QString auth = o.value(QStringLiteral("auth")).toString();
    if (auth == QLatin1String("bearer")) {
        p->auth = Profile::Auth::Bearer;
    } else if (auth == QLatin1String("token")) {
        p->auth = Profile::Auth::Token;
    } else if (auth.startsWith(QLatin1String("header:")) && auth.size() > 7) {
        p->auth = Profile::Auth::Header;
        p->authHeader = auth.mid(7).toLatin1();
    } else {
        return QStringLiteral("autenticação desconhecida: %1").arg(auth);
    }
    p->keyUrl = o.value(QStringLiteral("keyUrl")).toString();
    p->keyHint = o.value(QStringLiteral("keyHint")).toString();
    p->sharesKeyWith = o.value(QStringLiteral("sharesKeyWith")).toString();
    if (p->custom && !p->sharesKeyWith.isEmpty()) {
        // O endereço é do usuário: a chave de um provedor oficial não vai para lá.
        return QStringLiteral("personalizado não divide chave");
    }
    const QJsonObject headers = o.value(QStringLiteral("headers")).toObject();
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        p->headers.append({it.key().toLatin1(), it.value().toString().toUtf8()});
    }

    const double mb = o.value(QStringLiteral("maxUploadMB")).toDouble(25);
    if (mb <= 0) {
        return QStringLiteral("limite de envio inválido");
    }
    p->maxUploadBytes = qint64(mb * 1024 * 1024);
    p->modelField = o.value(QStringLiteral("modelField")).toString(QStringLiteral("model"));
    p->languageField = o.value(QStringLiteral("languageField")).toString();
    if (!parseVocabulary(o.value(QStringLiteral("vocabulary")).toString(), &p->vocabulary, &p->vocabularyField)) {
        return QStringLiteral("vocabulário desconhecido");
    }
    p->vocabularyMax = o.value(QStringLiteral("vocabularyMax")).toInt(100);
    p->termMaxChars = o.value(QStringLiteral("termMaxChars")).toInt(0);
    p->termMaxWords = o.value(QStringLiteral("termMaxWords")).toInt(0);
    if (p->vocabularyMax <= 0 || p->termMaxChars < 0 || p->termMaxWords < 0) {
        return QStringLiteral("limite de vocabulário inválido");
    }
    p->temperature = o.value(QStringLiteral("temperature")).toBool(false);
    p->responseFormat = o.value(QStringLiteral("responseFormat")).toString();
    p->extra = pairsOf(o.value(QStringLiteral("extra")).toObject());
    p->extraWithLanguage = pairsOf(o.value(QStringLiteral("extraWithLanguage")).toObject());
    p->modelsPath = o.value(QStringLiteral("modelsPath")).toString();
    if (!p->modelsPath.isEmpty() && !p->modelsPath.startsWith(QLatin1Char('/'))) {
        return QStringLiteral("caminho da lista de modelos inválido");
    }
    p->modelsFilter = o.value(QStringLiteral("modelsFilter")).toString();
    if (!p->modelsFilter.isEmpty() && !QRegularExpression(p->modelsFilter).isValid()) {
        return QStringLiteral("filtro de modelos inválido");
    }

    p->defaultModel = o.value(QStringLiteral("defaultModel")).toString();
    if (!p->custom && p->defaultModel.isEmpty()) {
        return QStringLiteral("sem modelo padrão");
    }
    for (const QJsonValue &v : o.value(QStringLiteral("models")).toArray()) {
        const QJsonObject m = v.toObject();
        Profile::Model model;
        model.id = m.value(QStringLiteral("id")).toString();
        if (model.id.isEmpty()) {
            return QStringLiteral("modelo sem id");
        }
        model.note = m.value(QStringLiteral("note")).toString();
        model.retires = m.value(QStringLiteral("retires")).toString();
        if (!model.retires.isEmpty() && !datePattern.match(model.retires).hasMatch()) {
            return QStringLiteral("data de desligamento inválida em %1").arg(model.id);
        }
        if (m.contains(QStringLiteral("languageField"))) {
            model.overridesLanguage = true;
            model.languageField = m.value(QStringLiteral("languageField")).toString();
        }
        if (m.contains(QStringLiteral("vocabulary"))) {
            model.overridesVocabulary = true;
            if (!parseVocabulary(m.value(QStringLiteral("vocabulary")).toString(), &model.vocabulary,
                                 &model.vocabularyField)) {
                return QStringLiteral("vocabulário desconhecido em %1").arg(model.id);
            }
        }
        if (m.contains(QStringLiteral("temperature"))) {
            model.overridesTemperature = true;
            model.temperature = m.value(QStringLiteral("temperature")).toBool();
        }
        p->models.append(model);
    }
    if (!p->defaultModel.isEmpty() && !p->models.isEmpty() && !p->findModel(p->defaultModel)) {
        return QStringLiteral("modelo padrão fora da lista");
    }
    return {};
}

} // namespace

const TranscriptionProfile::Model *TranscriptionProfile::findModel(const QString &model) const
{
    const Model *best = nullptr;
    for (const Model &m : models) {
        const bool exact = m.id == model;
        const bool versioned = model.startsWith(m.id + QLatin1Char('-'));
        if ((exact || versioned) && (!best || m.id.size() > best->id.size())) {
            best = &m;
        }
    }
    return best;
}

TranscriptionProfile TranscriptionProfile::forModel(const QString &model) const
{
    TranscriptionProfile p = *this;
    if (const Model *m = findModel(model)) {
        if (m->overridesLanguage) {
            p.languageField = m->languageField;
        }
        if (m->overridesVocabulary) {
            p.vocabulary = m->vocabulary;
            p.vocabularyField = m->vocabularyField;
        }
        if (m->overridesTemperature) {
            p.temperature = m->temperature;
        }
    }
    return p;
}

namespace TranscriptionProfiles {

QList<TranscriptionProfile> fromJson(const QByteArray &json, QString *error)
{
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &perr);
    if (!doc.isObject()) {
        if (error) {
            *error = perr.errorString();
        }
        return {};
    }
    QList<TranscriptionProfile> out;
    QSet<QString> ids;
    const QJsonArray providers = doc.object().value(QStringLiteral("providers")).toArray();
    for (int i = 0; i < providers.size(); ++i) {
        TranscriptionProfile p;
        QString why = parseProvider(providers.at(i).toObject(), &p);
        if (why.isEmpty() && ids.contains(p.id)) {
            why = QStringLiteral("id repetido");
        }
        if (!why.isEmpty()) {
            if (error) {
                *error = QStringLiteral("provedor %1 (%2): %3").arg(i).arg(p.id, why);
            }
            return {};
        }
        ids.insert(p.id);
        out.append(p);
    }
    if (out.isEmpty() && error) {
        *error = QStringLiteral("catálogo sem provedores");
    }
    return out;
}

const QList<TranscriptionProfile> &all()
{
    static const QList<TranscriptionProfile> profiles = [] {
        initTranscriptionCatalog();
        QFile f(QStringLiteral(":/surr/catalog/transcription.json"));
        QString error = QStringLiteral("não foi possível ler o arquivo");
        QList<TranscriptionProfile> l;
        if (f.open(QIODevice::ReadOnly)) {
            l = fromJson(f.readAll(), &error);
        }
        if (l.isEmpty()) {
            qCWarning(SURR_NET) << "catálogo de transcrição inválido:" << error;
        }
        return l;
    }();
    return profiles;
}

const TranscriptionProfile *find(const QString &id)
{
    for (const TranscriptionProfile &p : all()) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

TranscriptionProfile get(const QString &id)
{
    if (const TranscriptionProfile *p = find(id)) {
        return *p;
    }
    // Sem endereço nem caminho: o pedido nunca sai, e a tela diz o que falta.
    TranscriptionProfile empty;
    empty.id = id;
    empty.name = id;
    return empty;
}

} // namespace TranscriptionProfiles

} // namespace surr
