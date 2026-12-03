#include "PagesBackend.h"

#include "CustomWords.h"
#include "EnginePaths.h"
#include "FileChunks.h"
#include "FileTranscriber.h"
#include "HistoryStore.h"
#include "CloudProvider.h"
#include "ITranscriptionProvider.h"
#include "LlmClient.h"
#include "LlmModelInstaller.h"
#include "LocalProvider.h"
#include "ModelCatalog.h"
#include "ModelStore.h"
#include "PostProcessor.h"
#include "PromptLibrary.h"
#include "SecretStore.h"
#include "Services.h"
#include "Settings.h"
#include "SettingsWindow.h"
#include "SurrDebug.h"
#include "TextPipeline.h"
#include "TextReplacer.h"
#include "TranscriptionProfiles.h"
#include "surr_config.h"

#include <QClipboard>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDate>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QTimeZone>
#include <QUrl>

namespace surr {

namespace {
const QString kService = QStringLiteral(SURR_APP_ID);
const QString kPath = QStringLiteral("/Control");
const QString kIface = QStringLiteral("br.com.cepify.Surr.Control");

/// Chamada ao daemon sem esperar e sem subir daemon nenhum.
void callDaemon(QObject *context, const QString &method, const QVariantList &args,
                std::function<void(bool ok)> done = nullptr)
{
    QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kIface, method);
    m.setArguments(args);
    m.setAutoStartService(false);
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 5000), context);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, context, [w, done](QDBusPendingCallWatcher *) {
        w->deleteLater();
        if (done) {
            done(!w->isError());
        }
    });
}

QString localPath(const QString &fileUrl)
{
    const QUrl u(fileUrl);
    return u.isLocalFile() ? u.toLocalFile() : fileUrl;
}

QString sizeText(qint64 bytes)
{
    return bytes >= 1024LL * 1024 * 1024 ? QStringLiteral("%1 GB").arg(QLocale().toString(bytes / 1073741824.0, 'f', 1))
                                         : QStringLiteral("%1 MB").arg(bytes / 1048576);
}
} // namespace

// ===========================================================================
// Modelos locais
// ===========================================================================

struct ModelsBackend::Private {
    SettingsBackend *settings = nullptr;
    ModelStore *store = nullptr;
    QHash<QString, double> progress;
    /// O que o daemon disse de cada modelo: download e conferência acontecem
    /// lá, e o arquivo local sozinho não conta isso.
    QHash<QString, QString> remote;
    QVariantList devices;
    QString testResult;
    bool testing = false;
    LocalProvider *tester = nullptr;
};

ModelsBackend::ModelsBackend(SettingsBackend *settings, QObject *parent) : QObject(parent), d(new Private)
{
    d->settings = settings;
    d->store = new ModelStore(ModelCatalog::builtin(), ModelStore::defaultDirectory(), this);
    connect(d->store, &ModelStore::stateChanged, this, [this] { Q_EMIT changed(); });
    d->store->refresh();
    // Downloads já em curso quando a janela abre.
    {
        QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kIface, QStringLiteral("modelStates"));
        m.setAutoStartService(false);
        auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 5000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            w->deleteLater();
            const QDBusMessage reply = w->reply();
            if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
                return;
            }
            const QJsonObject o = QJsonDocument::fromJson(reply.arguments().constFirst().toString().toUtf8()).object();
            for (auto it = o.begin(); it != o.end(); ++it) {
                d->remote.insert(it.key(), it.value().toString());
            }
            Q_EMIT changed();
        });
    }
    auto bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kIface, QStringLiteral("modelStateChanged"), this,
                SLOT(onModelState(QString, QString)));
    bus.connect(kService, kPath, kIface, QStringLiteral("modelDownloadProgress"), this,
                SLOT(onProgress(QString, qlonglong, qlonglong)));

    // Dispositivos: o próprio motor diz o que enxerga (sem bloquear a janela).
    const QString engine = EnginePaths::engine();
    if (!engine.isEmpty()) {
        auto *p = new QProcess(this);
        connect(p, &QProcess::finished, this, [this, p](int code) {
            p->deleteLater();
            if (code != 0) {
                return;
            }
            const QJsonObject o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
            d->devices.clear();
            for (const auto &v : o.value(QStringLiteral("devices")).toArray()) {
                const QJsonObject dev = v.toObject();
                if (dev.value(QStringLiteral("type")).toString() == QLatin1String("gpu")) {
                    d->devices.append(QVariantMap{{QStringLiteral("uuid"), dev.value(QStringLiteral("uuid")).toString()},
                                                  {QStringLiteral("name"), dev.value(QStringLiteral("description")).toString()}});
                }
            }
            Q_EMIT devicesChanged();
        });
        p->start(engine, {QStringLiteral("--devices")});
    }
}

ModelsBackend::~ModelsBackend() { delete d; }

void ModelsBackend::onModelState(const QString &id, const QString &state)
{
    d->remote.insert(id, state);
    d->store->refresh();
    Q_EMIT changed();
}

void ModelsBackend::onProgress(const QString &id, qlonglong received, qlonglong total)
{
    d->progress.insert(id, total > 0 ? double(received) / total : 0.0);
    Q_EMIT changed();
}

QVariantList ModelsBackend::entries() const
{
    QVariantList out;
    for (const ModelEntry &e : d->store->catalog().models()) {
        QString state = ModelStore::stateName(d->store->state(e.id));
        const QString r = d->remote.value(e.id);
        if (r == QLatin1String("downloading") || r == QLatin1String("verifying")) {
            state = r;
        }
        QString wer;
        if (!e.benchWer.isEmpty()) {
            wer = QStringLiteral("FLEURS %1% · MuPe %2% · CORAA %3% · média %4%")
                      .arg(QLocale().toString(e.benchWer.value(QStringLiteral("fleurs")).toDouble(), 'f', 2),
                           QLocale().toString(e.benchWer.value(QStringLiteral("mupe")).toDouble(), 'f', 2),
                           QLocale().toString(e.benchWer.value(QStringLiteral("coraa")).toDouble(), 'f', 2),
                           QLocale().toString(e.benchWer.value(QStringLiteral("media")).toDouble(), 'f', 2));
        }
        out.append(QVariantMap{
            {QStringLiteral("id"), e.id},
            {QStringLiteral("name"), e.name},
            {QStringLiteral("description"), e.description},
            {QStringLiteral("size"), sizeText(e.bytes)},
            {QStringLiteral("languages"), e.languages.size() > 8 ? QStringLiteral("%1 idiomas").arg(e.languages.size())
                                                                  : e.languages.join(QStringLiteral(", "))},
            {QStringLiteral("license"), e.license},
            {QStringLiteral("licenseUrl"), e.licenseUrl},
            {QStringLiteral("attribution"), e.attribution},
            {QStringLiteral("wer"), wer},
            {QStringLiteral("state"), state},
            {QStringLiteral("progress"), d->progress.value(e.id, 0.0)},
            {QStringLiteral("recommendedCpu"), e.recommendedCpu},
            {QStringLiteral("isDefault"), e.isDefault},
            {QStringLiteral("custom"), false},
        });
    }
    // O avulso tem os mesmos campos que a página lê dos do catálogo. Sem o
    // "progress", a barra de download (escondida, mas ligada ao valor) fazia o
    // QML avisar "Unable to assign [undefined] to double" a cada abertura da
    // página — visto no log do surr instalado, com um modelo posto à mão.
    for (const QString &c : d->store->customModels()) {
        out.append(QVariantMap{{QStringLiteral("id"), c}, {QStringLiteral("name"), c},
                               {QStringLiteral("description"), QStringLiteral("Modelo avulso posto na pasta de modelos.")},
                               {QStringLiteral("size"), sizeText(QFileInfo(d->store->filePath(c)).size())},
                               {QStringLiteral("state"), QStringLiteral("ready")},
                               {QStringLiteral("progress"), 0.0},
                               {QStringLiteral("recommendedCpu"), false},
                               {QStringLiteral("isDefault"), false},
                               {QStringLiteral("custom"), true}});
    }
    return out;
}

QVariantList ModelsBackend::devices() const { return d->devices; }
QString ModelsBackend::testResult() const { return d->testResult; }
bool ModelsBackend::testing() const { return d->testing; }
QString ModelsBackend::benchNote() const { return d->store->catalog().benchNote(); }

void ModelsBackend::download(const QString &id)
{
    d->progress.insert(id, 0.0);
    d->remote.insert(id, QStringLiteral("downloading"));
    Q_EMIT changed();
    callDaemon(this, QStringLiteral("downloadModel"), {id}, [this, id](bool ok) {
        if (!ok) {
            d->remote.remove(id);
            Q_EMIT changed();
            d->settings->showStatus(QStringLiteral("O surr precisa estar rodando para baixar modelos (o download continua mesmo com esta janela fechada)."));
        }
    });
}

void ModelsBackend::cancelDownload(const QString &id) { callDaemon(this, QStringLiteral("cancelModelDownload"), {id}); }

void ModelsBackend::remove(const QString &id)
{
    // Pelo daemon, que descarrega o modelo antes se ele estiver em uso; sem
    // daemon, apaga daqui mesmo.
    callDaemon(this, QStringLiteral("deleteModel"), {id}, [this, id](bool ok) {
        if (!ok) {
            d->store->remove(id);
        }
        d->store->refresh();
        Q_EMIT changed();
    });
}

void ModelsBackend::refresh()
{
    d->store->refresh();
    Q_EMIT changed();
}

void ModelsBackend::test()
{
    const QString clip = EnginePaths::sampleClip();
    const QString model = d->settings->v(QStringLiteral("Local/model")).toString();
    const QString path = d->store->readyPath(model);
    if (clip.isEmpty() || path.isEmpty()) {
        d->testResult = path.isEmpty() ? QStringLiteral("Baixe o modelo escolhido antes de testar.")
                                       : QStringLiteral("O clipe de teste não foi encontrado.");
        Q_EMIT testChanged();
        return;
    }
    delete d->tester;
    d->tester = new LocalProvider(this);
    d->tester->setEnginePath(EnginePaths::engine());
    d->tester->setModel(model, path);
    d->tester->setAccelerator(d->settings->v(QStringLiteral("Local/accelerator")).toString());
    d->tester->setGpuDevice(d->settings->v(QStringLiteral("Local/gpuDevice")).toString());
    d->tester->setUnloadMinutes(0);
    d->testing = true;
    d->testResult = QStringLiteral("Carregando o modelo e transcrevendo o clipe de teste…");
    Q_EMIT testChanged();
    connect(d->tester, &LocalProvider::loadedChanged, this, [this](bool loaded, const QString &backend) {
        if (loaded) {
            d->testResult = QStringLiteral("Modelo carregado (%1); transcrevendo…").arg(backend);
            Q_EMIT testChanged();
        }
    });
    connect(d->tester, &ITranscriptionProvider::finished, this, [this](const TranscriptionResult &r) {
        d->testing = false;
        d->testResult = QStringLiteral("Funcionou em %1 ms (com o carregamento): \"%2\"%3")
                            .arg(r.latency.count())
                            .arg(r.text, r.notice.isEmpty() ? QString() : QStringLiteral(" — ") + r.notice);
        Q_EMIT testChanged();
    });
    connect(d->tester, &ITranscriptionProvider::failed, this, [this](const TranscriptionFailure &f) {
        d->testing = false;
        d->testResult = f.message;
        Q_EMIT testChanged();
    });
    ITranscriptionProvider::Options o;
    o.language = QStringLiteral("pt");
    d->tester->transcribe(clip, o);
}

// ===========================================================================
// Histórico
// ===========================================================================

namespace {
constexpr int kPageSize = 50;
}

struct HistoryModel::Private {
    Settings *settings = nullptr;
    SecretStore *secrets = nullptr;
    QNetworkAccessManager *nam = nullptr;
    HistoryStore store;
    bool opened = false;
    QList<HistoryEntry> rows;
    HistoryFilter filter;
    int total = 0;
    QString state = QStringLiteral("loading");
    QString error;
    QString busy;
    ITranscriptionProvider *retranscriber = nullptr;
    PostProcessor *post = nullptr;
};

HistoryModel::HistoryModel(Settings *settings, SecretStore *secrets, QNetworkAccessManager *nam, QObject *parent)
    : QAbstractListModel(parent), d(new Private)
{
    d->settings = settings;
    d->secrets = secrets;
    d->nam = nam;
    QDBusConnection::sessionBus().connect(kService, kPath, kIface, QStringLiteral("historyChanged"), this,
                                          SLOT(onHistoryChanged()));
}

HistoryModel::~HistoryModel() { delete d; }

void HistoryModel::onHistoryChanged() { reload(); }

int HistoryModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(d->rows.size()); }

QHash<int, QByteArray> HistoryModel::roleNames() const
{
    return {{IdRole, "entryId"},       {WhenRole, "when"},         {SourceRole, "source"},
            {SourceNameRole, "sourceName"}, {RawRole, "rawText"},  {FinalRole, "finalText"},
            {PostProcessedRole, "postProcessed"}, {ProviderRole, "provider"}, {ModelRole, "modelName"},
            {DurationRole, "duration"}, {LatencyRole, "latency"},  {AudioUrlRole, "audioUrl"},
            {FavoriteRole, "favorite"}, {StatusRole, "status"},    {ErrorRole, "failure"},
            {LlmRole, "llm"}};
}

QVariant HistoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= d->rows.size()) {
        return {};
    }
    const HistoryEntry &e = d->rows.at(index.row());
    switch (role) {
    case IdRole:
        return e.id;
    case WhenRole:
        // Gravado em UTC; mostrado no fuso do usuário.
        return QLocale().toString(e.createdAt.toLocalTime(), QLocale::ShortFormat);
    case SourceRole:
        return e.source;
    case SourceNameRole:
        return e.sourceName;
    case RawRole:
        return e.rawText;
    case FinalRole:
        return e.finalText;
    case PostProcessedRole:
        return e.postProcessed;
    case ProviderRole:
        return e.provider;
    case ModelRole:
        return e.model;
    case DurationRole:
        return QStringLiteral("%1 s").arg(QLocale().toString(e.durationMs / 1000.0, 'f', 1));
    case LatencyRole:
        return e.latencyMs;
    case AudioUrlRole: {
        const QString p = d->store.recordingPath(e.audioFile);
        return !p.isEmpty() && QFile::exists(p) ? QUrl::fromLocalFile(p).toString() : QString();
    }
    case FavoriteRole:
        return e.favorite;
    case StatusRole:
        return e.status;
    case ErrorRole:
        return e.error;
    case LlmRole:
        return e.llmProvider.isEmpty() ? QString() : e.llmProvider + QLatin1Char('/') + e.llmModel;
    }
    return {};
}

QString HistoryModel::query() const { return d->filter.query; }
void HistoryModel::setQuery(const QString &q)
{
    if (q == d->filter.query) {
        return;
    }
    d->filter.query = q;
    Q_EMIT queryChanged();
    reload();
}
QString HistoryModel::statusFilter() const { return d->filter.status; }
void HistoryModel::setStatusFilter(const QString &s)
{
    if (s == d->filter.status) {
        return;
    }
    d->filter.status = s;
    Q_EMIT queryChanged();
    reload();
}
bool HistoryModel::favoritesOnly() const { return d->filter.favoritesOnly; }
void HistoryModel::setFavoritesOnly(bool f)
{
    if (f == d->filter.favoritesOnly) {
        return;
    }
    d->filter.favoritesOnly = f;
    Q_EMIT queryChanged();
    reload();
}
int HistoryModel::total() const { return d->total; }
bool HistoryModel::canLoadMore() const { return d->rows.size() < d->total; }
QString HistoryModel::state() const { return d->state; }
QString HistoryModel::errorText() const { return d->error; }
QString HistoryModel::busyText() const { return d->busy; }

void HistoryModel::reload()
{
    if (!d->opened) {
        d->opened = d->store.open();
        if (!d->opened) {
            d->state = QStringLiteral("error");
            d->error = QStringLiteral("Não foi possível abrir o histórico.");
            Q_EMIT loaded();
            return;
        }
    }
    beginResetModel();
    d->rows = d->store.list(d->filter, 0, kPageSize);
    endResetModel();
    d->total = d->store.count(d->filter);
    d->state = d->rows.isEmpty() ? QStringLiteral("empty") : QStringLiteral("ready");
    Q_EMIT loaded();
}

void HistoryModel::loadMore()
{
    const QList<HistoryEntry> more = d->store.list(d->filter, int(d->rows.size()), kPageSize);
    if (more.isEmpty()) {
        return;
    }
    beginInsertRows({}, int(d->rows.size()), int(d->rows.size() + more.size() - 1));
    d->rows.append(more);
    endInsertRows();
    Q_EMIT loaded();
}

void HistoryModel::copy(qlonglong id, bool raw)
{
    const HistoryEntry e = d->store.get(id);
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(raw ? e.rawText : e.finalText);
        Q_EMIT notice(QStringLiteral("Copiado para a área de transferência."));
    }
}

void HistoryModel::toggleFavorite(qlonglong id)
{
    const HistoryEntry e = d->store.get(id);
    d->store.setFavorite(id, !e.favorite);
    for (int i = 0; i < d->rows.size(); ++i) {
        if (d->rows[i].id == id) {
            d->rows[i].favorite = !e.favorite;
            Q_EMIT dataChanged(index(i), index(i), {FavoriteRole});
        }
    }
}

void HistoryModel::remove(qlonglong id)
{
    if (d->store.remove(id)) {
        reload();
        Q_EMIT notice(QStringLiteral("Registro apagado, com a gravação."));
    }
}

void HistoryModel::removeAll()
{
    if (d->store.removeAll()) {
        reload();
        Q_EMIT notice(QStringLiteral("Histórico apagado, com todas as gravações."));
    }
}

bool HistoryModel::exportEntry(qlonglong id, const QString &fileUrl)
{
    const HistoryEntry e = d->store.get(id);
    const QString path = localPath(fileUrl);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        Q_EMIT notice(QStringLiteral("Não foi possível gravar o arquivo."));
        return false;
    }
    const QString when = QLocale().toString(e.createdAt.toLocalTime(), QLocale::LongFormat);
    const QString content = path.endsWith(QLatin1String(".md"))
        ? QStringLiteral("# Ditado de %1\n\n%2\n").arg(when, e.finalText)
        : e.finalText + QLatin1Char('\n');
    const QByteArray bytes = content.toUtf8();
    if (f.write(bytes) != bytes.size() || !f.flush()) {
        Q_EMIT notice(QStringLiteral("Não foi possível gravar o arquivo."));
        return false;
    }
    Q_EMIT notice(QStringLiteral("Exportado para %1.").arg(QFileInfo(path).fileName()));
    return true;
}

void HistoryModel::retranscribe(qlonglong id, const QString &provider, const QString &model)
{
    const HistoryEntry e = d->store.get(id);
    const QString wav = d->store.recordingPath(e.audioFile);
    if (wav.isEmpty() || !QFile::exists(wav)) {
        Q_EMIT notice(QStringLiteral("Este registro não tem gravação para retranscrever."));
        return;
    }
    delete d->retranscriber;
    QString problem;
    d->retranscriber = Services::makeTranscriber(provider, model, *d->settings, *d->secrets, d->nam, this, nullptr, &problem);
    if (!d->retranscriber) {
        Q_EMIT notice(problem);
        return;
    }
    d->busy = QStringLiteral("Retranscrevendo…");
    Q_EMIT busyChanged();
    connect(d->retranscriber, &ITranscriptionProvider::finished, this, [this, id](const TranscriptionResult &r) {
        HistoryEntry e = d->store.get(id);
        const CustomWords words(d->settings->customWords(), d->settings->customWordsThreshold());
        e.rawText = r.text;
        e.finalText = TextReplacer(d->settings->replacements()).apply(words.apply(r.text));
        e.provider = r.provider;
        e.model = r.model;
        e.latencyMs = r.latency.count();
        e.status = QStringLiteral("ok");
        e.error.clear();
        e.postProcessed = false;
        d->store.update(e);
        d->busy.clear();
        Q_EMIT busyChanged();
        reload();
        Q_EMIT notice(QStringLiteral("Retranscrito por %1.").arg(r.provider));
    });
    connect(d->retranscriber, &ITranscriptionProvider::failed, this, [this](const TranscriptionFailure &f) {
        d->busy.clear();
        Q_EMIT busyChanged();
        Q_EMIT notice(f.message);
    });
    ITranscriptionProvider::Options o;
    o.language = d->settings->language();
    d->retranscriber->transcribe(wav, o);
}

void HistoryModel::reprocess(qlonglong id)
{
    const PostProcessConfig c = Services::postProcessConfig(*d->settings, *d->secrets);
    if (c.providerId.isEmpty()) {
        Q_EMIT notice(QStringLiteral("Escolha um provedor na página Pós-processamento."));
        return;
    }
    if (!d->post) {
        d->post = new PostProcessor(d->nam, this);
    }
    const HistoryEntry e = d->store.get(id);
    const QString source = e.rawText.isEmpty() ? e.finalText : e.rawText;
    d->busy = QStringLiteral("Refinando…");
    Q_EMIT busyChanged();
    d->post->run(c, source, [this, id, c](const PostProcessOutcome &o) {
        d->busy.clear();
        Q_EMIT busyChanged();
        if (!o.ok) {
            Q_EMIT notice(PostProcessor::noticeFor(o.failure).replace(QStringLiteral("colado sem refinar"),
                                                                      QStringLiteral("o texto ficou como estava")));
            return;
        }
        HistoryEntry e = d->store.get(id);
        // As mesmas garantias de grafia do ditado depois do LLM.
        TextContext context;
        context.customWords = d->settings->customWords();
        context.customWordsThreshold = d->settings->customWordsThreshold();
        context.replacements = d->settings->replacements();
        e.finalText = TextPipeline::afterPostProcess(o.text, context);
        e.postProcessed = true;
        e.promptName = c.promptName;
        e.llmProvider = c.providerId;
        e.llmModel = o.model;
        d->store.update(e);
        reload();
        Q_EMIT notice(QStringLiteral("Refinado em %1 ms.").arg(o.latencyMs));
    });
}

// ===========================================================================
// Arquivo
// ===========================================================================

struct FileBackend::Private {
    FileTranscriber *transcriber = nullptr;
    bool running = false;
    QString stage;
    double fraction = 0;
    QString error;
    QString fileName;
    FileTranscription result;
};

FileBackend::FileBackend(Settings *settings, SecretStore *secrets, QObject *parent) : QObject(parent), d(new Private)
{
    d->transcriber = new FileTranscriber(settings, secrets, this);
    connect(d->transcriber, &FileTranscriber::progress, this, [this](const QString &stage, double f) {
        d->stage = stage;
        d->fraction = f;
        Q_EMIT changed();
    });
}

FileBackend::~FileBackend() { delete d; }

bool FileBackend::running() const { return d->running; }
QString FileBackend::stage() const { return d->stage; }
double FileBackend::fraction() const { return d->fraction; }
QString FileBackend::resultText() const { return d->result.text; }
QString FileBackend::error() const { return d->error; }
QString FileBackend::fileName() const { return d->fileName; }
bool FileBackend::hasTimestamps() const { return !d->result.segments.isEmpty(); }

void FileBackend::start(const QString &fileUrl, const QString &provider, const QString &model)
{
    if (d->running) {
        return;
    }
    const QString path = localPath(fileUrl);
    d->fileName = QFileInfo(path).fileName();
    d->error.clear();
    d->result = {};
    d->running = true;
    d->stage = QStringLiteral("Começando…");
    d->fraction = 0;
    Q_EMIT changed();
    d->transcriber->start({path, provider, model, QString()}, [this](const FileTranscription &r) {
        d->running = false;
        d->result = r;
        d->error = r.ok ? QString() : r.error;
        d->stage = r.ok ? QStringLiteral("Pronto: %1 s de áudio em %2 s")
                              .arg(QLocale().toString(r.durationMs / 1000.0, 'f', 1),
                                   QLocale().toString(r.elapsedMs / 1000.0, 'f', 1))
                        : QString();
        Q_EMIT changed();
    });
}

void FileBackend::cancel() { d->transcriber->cancel(); }

void FileBackend::copy()
{
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(d->result.text);
    }
}

bool FileBackend::save(const QString &fileUrl)
{
    const QString path = localPath(fileUrl);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        d->error = QStringLiteral("Não foi possível gravar o arquivo.");
        Q_EMIT changed();
        return false;
    }
    const QByteArray bytes = FileTranscriber::render(d->result, FileTranscriber::formatFromPath(path), d->fileName).toUtf8();
    if (f.write(bytes) != bytes.size() || !f.flush()) {
        d->error = QStringLiteral("Não foi possível gravar o arquivo.");
        Q_EMIT changed();
        return false;
    }
    return true;
}

// ===========================================================================
// Pós-processamento
// ===========================================================================

struct PostProcessBackend::Private {
    SettingsBackend *draft = nullptr;
    Settings *store = nullptr;
    SecretStore *secrets = nullptr;
    LlmClient *client = nullptr;
    PostProcessor *post = nullptr;
    QStringList models;
    QString modelsError;
    QVariantMap test;
    bool testing = false;
    int keys = 0;

    // 0.6: os modelos do surr. Quem instala é o daemon; aqui só o que a
    // página mostra.
    QNetworkAccessManager *nam = nullptr;
    ModelCatalog catalog;
    QHash<QString, QString> surrState;
    QHash<QString, QString> surrMessage;
    QHash<QString, double> surrProgress;
    /// Os nomes que o Ollama do rascunho diz ter (`/api/tags`).
    QStringList ollamaModels;
};

PostProcessBackend::PostProcessBackend(SettingsBackend *settings, Settings *store, SecretStore *secrets,
                                       QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->draft = settings;
    d->store = store;
    d->secrets = secrets;
    d->client = new LlmClient(nam, this);
    d->post = new PostProcessor(nam, this);
    connect(settings, &SettingsBackend::secretsChanged, this, [this] {
        ++d->keys;
        Q_EMIT keysChanged();
    });

    d->nam = nam;
    d->catalog = ModelCatalog::builtin();
    // Uma instalação já em curso (ou terminada) quando a janela abre.
    {
        QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kIface, QStringLiteral("postProcessModelStates"));
        m.setAutoStartService(false);
        auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 5000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            w->deleteLater();
            const QDBusMessage reply = w->reply();
            if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
                return;
            }
            const QJsonObject o = QJsonDocument::fromJson(reply.arguments().constFirst().toString().toUtf8()).object();
            for (auto it = o.begin(); it != o.end(); ++it) {
                const QJsonObject st = it.value().toObject();
                d->surrState.insert(it.key(), st.value(QStringLiteral("state")).toString());
                d->surrMessage.insert(it.key(), st.value(QStringLiteral("message")).toString());
            }
            Q_EMIT surrModelsChanged();
        });
    }
    auto bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kIface, QStringLiteral("postProcessModelStateChanged"), this,
                SLOT(onSurrModelState(QString, QString, QString)));
    bus.connect(kService, kPath, kIface, QStringLiteral("postProcessModelProgress"), this,
                SLOT(onSurrModelProgress(QString, qlonglong, qlonglong)));
}

PostProcessBackend::~PostProcessBackend() { delete d; }

QVariantList PostProcessBackend::providers() const
{
    QVariantList out;
    for (const LlmProfile &p : LlmProfiles::all()) {
        out.append(QVariantMap{{QStringLiteral("id"), p.id},
                               {QStringLiteral("name"), p.name},
                               {QStringLiteral("baseUrl"), p.baseUrl},
                               {QStringLiteral("local"), p.local},
                               {QStringLiteral("custom"), p.custom},
                               {QStringLiteral("needsKey"), p.needsKey},
                               {QStringLiteral("defaultModel"), p.defaultModel},
                               {QStringLiteral("modelHint"), p.modelHint}});
    }
    return out;
}

QVariantList PostProcessBackend::prompts() const
{
    QVariantList out;
    QStringList seen;
    for (const PromptEntry &p : PromptLibrary::builtins()) {
        const bool edited = !d->store->userPromptText(p.id).isEmpty();
        out.append(QVariantMap{{QStringLiteral("id"), p.id},
                               {QStringLiteral("name"), edited && !d->store->userPromptName(p.id).isEmpty()
                                                            ? d->store->userPromptName(p.id) : p.name},
                               {QStringLiteral("builtin"), true},
                               {QStringLiteral("edited"), edited}});
        seen << p.id;
    }
    for (const QString &id : d->store->userPromptIds()) {
        if (!seen.contains(id)) {
            out.append(QVariantMap{{QStringLiteral("id"), id},
                                   {QStringLiteral("name"), d->store->userPromptName(id)},
                                   {QStringLiteral("builtin"), false},
                                   {QStringLiteral("edited"), true}});
        }
    }
    return out;
}

QStringList PostProcessBackend::models() const { return d->models; }
QString PostProcessBackend::modelsError() const { return d->modelsError; }
QVariantMap PostProcessBackend::testResult() const { return d->test; }
bool PostProcessBackend::testing() const { return d->testing; }
int PostProcessBackend::keysRevision() const { return d->keys; }

bool PostProcessBackend::hasKey(const QString &provider, int) const
{
    return d->secrets->has(SecretStore::llmKeyName(provider));
}

QString PostProcessBackend::keySource(const QString &provider, int) const
{
    if (d->secrets->has(SecretStore::llmKeyName(provider))) {
        return QStringLiteral("own");
    }
    const QString base = d->draft->v(QStringLiteral("PostProcess.%1/baseUrl").arg(provider)).toString();
    if (base.trimmed().isEmpty() && !Services::transcriptionKeyForLlm(provider, *d->store, *d->secrets).isEmpty()) {
        return QStringLiteral("borrowed");
    }
    return {};
}

void PostProcessBackend::saveKey(const QString &provider, const QString &key)
{
    const bool ok = d->secrets->write(SecretStore::llmKeyName(provider), key.trimmed());
    d->draft->notifyChanged(ok ? QStringLiteral("Chave salva no KWallet.") : QStringLiteral("Não foi possível salvar a chave."));
}

void PostProcessBackend::clearKey(const QString &provider)
{
    d->secrets->remove(SecretStore::llmKeyName(provider));
    d->draft->notifyChanged(QStringLiteral("Chave removida."));
}

void PostProcessBackend::listModels(const QString &providerId)
{
    const LlmProfile *p = LlmProfiles::find(providerId);
    if (!p) {
        return;
    }
    d->models.clear();
    d->modelsError = QStringLiteral("Consultando…");
    Q_EMIT modelsChanged();
    const QString base = d->draft->v(QStringLiteral("PostProcess.%1/baseUrl").arg(providerId)).toString();
    QString key = d->secrets->read(SecretStore::llmKeyName(providerId));
    if (key.isEmpty() && base.trimmed().isEmpty()) {
        key = Services::transcriptionKeyForLlm(providerId, *d->store, *d->secrets);
    }
    d->client->listModels(*p, base, key,
                          [this](const QStringList &models, const QString &err) {
                              d->models = models;
                              d->models.sort();
                              d->modelsError = err.isEmpty() ? QString()
                                                             : QStringLiteral("Não deu para listar (%1); digite o nome à mão.").arg(err);
                              Q_EMIT modelsChanged();
                          });
}

QString PostProcessBackend::promptText(const QString &id) const
{
    const QString user = d->store->userPromptText(id);
    if (!user.isEmpty()) {
        return user;
    }
    const PromptEntry *b = PromptLibrary::builtin(id);
    return b ? b->text : QString();
}

void PostProcessBackend::savePrompt(const QString &id, const QString &name, const QString &text)
{
    QString pid = id.trimmed();
    if (pid.isEmpty()) {
        // Prompt novo: id a partir do nome, só letras e dígitos.
        pid = CustomWords::comparisonKey(name);
        if (pid.isEmpty()) {
            pid = QStringLiteral("meu");
        }
        const QString base = pid;
        for (int i = 2; PromptLibrary::builtin(pid) || d->store->userPromptIds().contains(pid); ++i) {
            pid = base + QString::number(i);
        }
    }
    d->store->setUserPrompt(pid, name, text);
    d->store->save();
    d->draft->notifyChanged(QStringLiteral("Prompt salvo."));
    Q_EMIT promptsChanged();
}

void PostProcessBackend::resetPrompt(const QString &id)
{
    d->store->removeUserPrompt(id);
    d->store->save();
    d->draft->notifyChanged(PromptLibrary::builtin(id) ? QStringLiteral("Prompt de fábrica restaurado.")
                                                       : QStringLiteral("Prompt apagado."));
    Q_EMIT promptsChanged();
}

QVariantList PostProcessBackend::surrModels() const
{
    QVariantList out;
    for (const PostProcessModelEntry &e : d->catalog.postProcessModels()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), e.id},
            {QStringLiteral("name"), e.name},
            {QStringLiteral("description"), e.description},
            {QStringLiteral("ollamaName"), e.ollamaName},
            {QStringLiteral("size"), sizeText(e.bytes)},
            {QStringLiteral("license"), e.license},
            {QStringLiteral("attribution"), e.attribution},
            {QStringLiteral("state"), d->surrState.value(e.id, QStringLiteral("idle"))},
            {QStringLiteral("message"), d->surrMessage.value(e.id)},
            {QStringLiteral("progress"), d->surrProgress.value(e.id, 0.0)},
            {QStringLiteral("installed"), d->ollamaModels.contains(e.ollamaName)},
        });
    }
    return out;
}

void PostProcessBackend::installSurrModel(const QString &id)
{
    // O endereço do rascunho, não o aplicado: é o Ollama que está na tela.
    const QString base = d->draft->v(QStringLiteral("PostProcess.ollama/baseUrl")).toString();
    d->surrState.insert(id, QStringLiteral("checking"));
    d->surrMessage.remove(id);
    d->surrProgress.insert(id, 0.0);
    Q_EMIT surrModelsChanged();
    callDaemon(this, QStringLiteral("installPostProcessModel"), {id, base}, [this, id](bool ok) {
        if (!ok) {
            d->surrState.insert(id, QStringLiteral("failed"));
            d->surrMessage.insert(id, QStringLiteral("O surr precisa estar rodando para baixar o modelo (o download "
                                                     "continua mesmo com esta janela fechada)."));
            Q_EMIT surrModelsChanged();
        }
    });
}

void PostProcessBackend::cancelSurrModel(const QString &id)
{
    callDaemon(this, QStringLiteral("cancelPostProcessModel"), {id});
}

void PostProcessBackend::refreshSurrModels()
{
    QUrl u = LlmModelInstaller::ollamaRoot(d->draft->v(QStringLiteral("PostProcess.ollama/baseUrl")).toString());
    u.setPath(u.path() + QStringLiteral("/api/tags"));
    QNetworkRequest req(u);
    req.setTransferTimeout(5'000);
    QNetworkReply *r = d->nam->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        // Sem resposta, nada se afirma: o botão de instalar continua lá, e a
        // instalação é quem explica que o Ollama não respondeu.
        QStringList names;
        const QJsonArray models =
            QJsonDocument::fromJson(r->readAll()).object().value(QStringLiteral("models")).toArray();
        for (const auto &m : models) {
            names << m.toObject().value(QStringLiteral("name")).toString();
        }
        d->ollamaModels = names;
        Q_EMIT surrModelsChanged();
    });
}

void PostProcessBackend::onSurrModelState(const QString &id, const QString &state, const QString &message)
{
    d->surrState.insert(id, state);
    d->surrMessage.insert(id, message);
    if (state != QLatin1String("downloading") && state != QLatin1String("sending")) {
        d->surrProgress.insert(id, 0.0);
    }
    Q_EMIT surrModelsChanged();
    if (state == QLatin1String("done")) {
        refreshSurrModels();
        if (const PostProcessModelEntry *e = d->catalog.findPostProcessModel(id)) {
            Q_EMIT surrModelInstalled(e->ollamaName);
        }
    }
}

void PostProcessBackend::onSurrModelProgress(const QString &id, qlonglong done, qlonglong total)
{
    d->surrProgress.insert(id, total > 0 ? double(done) / double(total) : 0.0);
    Q_EMIT surrModelsChanged();
}

void PostProcessBackend::test(const QString &text)
{
    // Testa o que está na tela (o rascunho), não o gravado.
    PostProcessConfig c;
    c.providerId = d->draft->v(QStringLiteral("PostProcess/provider")).toString();
    c.baseUrl = d->draft->v(QStringLiteral("PostProcess.%1/baseUrl").arg(c.providerId)).toString();
    c.model = d->draft->v(QStringLiteral("PostProcess.%1/model").arg(c.providerId)).toString();
    c.apiKey = d->secrets->read(SecretStore::llmKeyName(c.providerId));
    // Como o ditado (Services::postProcessConfig): sem chave própria, vale a
    // da Transcrição do mesmo provedor, só no endereço oficial.
    if (c.apiKey.isEmpty() && c.baseUrl.trimmed().isEmpty()) {
        c.apiKey = Services::transcriptionKeyForLlm(c.providerId, *d->store, *d->secrets);
    }
    const QString promptId = d->draft->v(QStringLiteral("PostProcess/prompt")).toString();
    c.promptName = promptId;
    c.promptText = promptText(promptId);
    c.terms = TextPipeline::fixedTerms(d->draft->hotwords(), d->draft->v(QStringLiteral("Text/customWords")).toString());
    c.replacements = d->draft->replacements();
    c.timeoutSeconds = d->draft->v(QStringLiteral("PostProcess/timeoutSeconds")).toInt();
    c.minLengthRatio = d->draft->v(QStringLiteral("PostProcess/minLengthRatio")).toDouble();
    c.maxLengthRatio = d->draft->v(QStringLiteral("PostProcess/maxLengthRatio")).toDouble();
    d->testing = true;
    d->test = {};
    Q_EMIT testChanged();
    d->post->run(c, text, [this, text](const PostProcessOutcome &o) {
        d->testing = false;
        d->test = QVariantMap{{QStringLiteral("before"), text},
                              {QStringLiteral("after"), o.ok ? o.text : text},
                              {QStringLiteral("ok"), o.ok},
                              {QStringLiteral("latencyMs"), o.latencyMs},
                              {QStringLiteral("message"), o.ok ? QStringLiteral("Refinado em %1 ms por %2.").arg(o.latencyMs).arg(o.model)
                                                               : PostProcessor::noticeFor(o.failure)}};
        Q_EMIT testChanged();
    });
}

// --------------------------------------------------------------------------

struct TranscriptionBackend::Private {
    SettingsBackend *draft = nullptr;
    Settings *store = nullptr;
    SecretStore *secrets = nullptr;
    QNetworkAccessManager *nam = nullptr;
    QStringList models;
    QString modelsStatus;
    bool modelsFailed = false;
    int keys = 0;
    /// Só a resposta do último pedido de lista vale: trocar de provedor no
    /// meio da consulta não pode encher a lista com os modelos do anterior.
    int listRequest = 0;
};

TranscriptionBackend::TranscriptionBackend(SettingsBackend *settings, Settings *store, SecretStore *secrets,
                                           QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->draft = settings;
    d->store = store;
    d->secrets = secrets;
    d->nam = nam;
    connect(settings, &SettingsBackend::secretsChanged, this, [this] {
        ++d->keys;
        Q_EMIT keysChanged();
    });
}

TranscriptionBackend::~TranscriptionBackend() { delete d; }

QVariantList TranscriptionBackend::providers() const
{
    QVariantList out;
    for (const TranscriptionProfile &p : TranscriptionProfiles::all()) {
        QVariantList models;
        for (const TranscriptionProfile::Model &m : p.models) {
            models.append(QVariantMap{{QStringLiteral("id"), m.id}, {QStringLiteral("note"), m.note}});
        }
        out.append(QVariantMap{{QStringLiteral("id"), p.id},
                               {QStringLiteral("name"), p.name},
                               {QStringLiteral("description"), p.description},
                               {QStringLiteral("privacy"), p.privacy},
                               {QStringLiteral("vocabularyNote"), p.vocabularyNote},
                               {QStringLiteral("custom"), p.custom},
                               {QStringLiteral("needsKey"), p.needsKey},
                               {QStringLiteral("keyUrl"), p.keyUrl},
                               {QStringLiteral("keyHint"), p.keyHint},
                               {QStringLiteral("sharesKeyWith"), p.sharesKeyWith},
                               {QStringLiteral("defaultModel"), p.defaultModel},
                               {QStringLiteral("listsModels"), !p.modelsPath.isEmpty()},
                               {QStringLiteral("models"), models}});
    }
    return out;
}

QStringList TranscriptionBackend::models() const { return d->models; }
QString TranscriptionBackend::modelsStatus() const { return d->modelsStatus; }
bool TranscriptionBackend::modelsFailed() const { return d->modelsFailed; }
int TranscriptionBackend::keysRevision() const { return d->keys; }

QString TranscriptionBackend::keySource(const QString &provider, int) const
{
    switch (Services::transcriptionKey(provider, *d->store, *d->secrets).source) {
    case Services::KeySource::Own:
        return QStringLiteral("own");
    case Services::KeySource::Environment:
        return QStringLiteral("env");
    case Services::KeySource::Borrowed:
        return QStringLiteral("borrowed");
    case Services::KeySource::None:
        break;
    }
    return {};
}

void TranscriptionBackend::saveKey(const QString &provider, const QString &key)
{
    const TranscriptionProfile p = TranscriptionProfiles::get(provider);
    const bool ok = d->secrets->write(SecretStore::transcriptionKeyName(provider), key.trimmed());
    d->draft->notifyChanged(ok ? QStringLiteral("Chave de %1 salva no KWallet.").arg(p.name)
                               : QStringLiteral("Não foi possível salvar a chave."));
}

void TranscriptionBackend::clearKey(const QString &provider)
{
    const TranscriptionProfile p = TranscriptionProfiles::get(provider);
    d->secrets->remove(SecretStore::transcriptionKeyName(provider));
    d->draft->notifyChanged(QStringLiteral("Chave de %1 removida.").arg(p.name));
}

void TranscriptionBackend::listModels(const QString &provider)
{
    const TranscriptionProfile *p = TranscriptionProfiles::find(provider);
    if (!p) {
        return;
    }
    const int request = ++d->listRequest;
    d->models.clear();
    d->modelsFailed = false;
    d->modelsStatus = QStringLiteral("Consultando…");
    Q_EMIT modelsChanged();
    // O endereço do rascunho: listar testa o que está na tela.
    const QString base = d->draft->v(QStringLiteral("Transcription.%1/baseUrl").arg(provider)).toString();
    const QString key = Services::transcriptionKey(provider, *d->store, *d->secrets).key;
    CloudProvider::listModels(*p, base, key, d->nam, this,
                              [this, request](const QStringList &models, const QString &error) {
                                  if (request != d->listRequest) {
                                      return;
                                  }
                                  d->models = models;
                                  d->modelsFailed = !error.isEmpty();
                                  d->modelsStatus = !error.isEmpty()
                                      ? QStringLiteral("Não deu para listar (%1); digite o nome à mão.").arg(error)
                                      : models.isEmpty()
                                      ? QStringLiteral("O provedor respondeu, mas sem modelos de transcrição na lista.")
                                      : models.size() == 1
                                      ? QStringLiteral("1 modelo na lista do provedor.")
                                      : QStringLiteral("%1 modelos na lista do provedor.").arg(models.size());
                                  Q_EMIT modelsChanged();
                              });
}

QString TranscriptionBackend::modelNote(const QString &provider, const QString &model) const
{
    const TranscriptionProfile p = TranscriptionProfiles::get(provider);
    const QString effective = model.trimmed().isEmpty() ? p.defaultModel : model.trimmed();
    const TranscriptionProfile::Model *m = p.findModel(effective);
    if (!m) {
        return {};
    }
    QString note = m->note;
    if (!m->retires.isEmpty()) {
        const QDate date = QDate::fromString(m->retires, Qt::ISODate);
        const QString when = QLocale(QLocale::Portuguese, QLocale::Brazil).toString(date, QStringLiteral("dd/MM/yyyy"));
        note = (note.isEmpty() ? QString() : note + QLatin1Char(' '))
            + QStringLiteral("Sai do ar em %1; prefira %2.").arg(when, p.defaultModel);
    }
    return note;
}

QString TranscriptionBackend::privacyFor(const QString &provider, const QString &baseUrl) const
{
    const TranscriptionProfile p = TranscriptionProfiles::get(provider);
    if (!p.custom) {
        return p.privacy.isEmpty() ? QStringLiteral("O áudio de cada ditado vai para o provedor %1.").arg(p.name)
                                   : p.privacy;
    }
    const QUrl url = CloudProvider::endpointFor(p, baseUrl);
    if (!url.isValid() || url.host().isEmpty()) {
        return QStringLiteral("O áudio vai para o servidor deste endereço.");
    }
    if (LlmClient::isLoopback(url)) {
        return QStringLiteral("O servidor roda neste computador: o áudio não sai daqui.");
    }
    return QStringLiteral("O áudio de cada ditado vai para o servidor em %1.").arg(url.host());
}

QVariantList TranscriptionBackend::serviceOptions(int) const
{
    QVariantList out{QVariantMap{{QStringLiteral("id"), QStringLiteral("local")},
                                 {QStringLiteral("label"), QStringLiteral("Local (modelo escolhido em Modelos locais)")}}};
    // Só o que já funciona: com endereço, chave e modelo gravados. O provedor
    // ativo da nuvem vem primeiro.
    const QString active = Services::cloudProviderId(*d->store);
    QVariantList cloud;
    for (const TranscriptionProfile &p : TranscriptionProfiles::all()) {
        CloudProvider probe(p, d->nam);
        Services::configureCloud(&probe, p.id, QString(), *d->store, *d->secrets);
        if (!probe.isConfigured()) {
            continue;
        }
        const QVariantMap entry{{QStringLiteral("id"), p.id}, {QStringLiteral("label"), p.name}};
        if (p.id == active) {
            cloud.prepend(entry);
        } else {
            cloud.append(entry);
        }
    }
    return out + cloud;
}

} // namespace surr
