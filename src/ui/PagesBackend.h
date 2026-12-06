#pragma once

#include <QAbstractListModel>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QNetworkAccessManager;

namespace surr {

class SettingsBackend;
class HistoryStore;
class ModelStore;
class LocalProvider;
class PostProcessor;
class FileTranscriber;
class Settings;
class SecretStore;

/**
 * "Local models" page: the catalog, the state of each model and the actions.
 * The daemon does the downloading (the download survives the window being
 * closed); the window only asks over D-Bus and listens to the progress.
 */
class ModelsBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString testResult READ testResult NOTIFY testChanged)
    Q_PROPERTY(bool testing READ testing NOTIFY testChanged)
    Q_PROPERTY(QString benchNote READ benchNote CONSTANT)
public:
    explicit ModelsBackend(SettingsBackend *settings, QObject *parent = nullptr);
    ~ModelsBackend() override;

    QVariantList entries() const;
    QVariantList devices() const;
    QString testResult() const;
    bool testing() const;
    QString benchNote() const;

    Q_INVOKABLE void download(const QString &id);
    Q_INVOKABLE void cancelDownload(const QString &id);
    Q_INVOKABLE void remove(const QString &id);
    /// Transcribes the embedded clip with the draft's model and accelerator.
    Q_INVOKABLE void test();
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void changed();
    void devicesChanged();
    void testChanged();

private Q_SLOTS:
    void onModelState(const QString &id, const QString &state);
    void onProgress(const QString &id, qlonglong received, qlonglong total);

private:
    struct Private;
    Private *d;
};

/// "History" page: paged list, search, filters and per-item actions.
class HistoryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter NOTIFY queryChanged)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY queryChanged)
    Q_PROPERTY(int total READ total NOTIFY loaded)
    Q_PROPERTY(bool canLoadMore READ canLoadMore NOTIFY loaded)
    /// `loading`, `ready`, `empty` or `error` — the page states.
    Q_PROPERTY(QString state READ state NOTIFY loaded)
    Q_PROPERTY(QString errorText READ errorText NOTIFY loaded)
    Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
public:
    enum Roles {
        IdRole = Qt::UserRole + 1, WhenRole, SourceRole, SourceNameRole, RawRole, FinalRole, PostProcessedRole,
        ProviderRole, ModelRole, DurationRole, LatencyRole, AudioUrlRole, FavoriteRole, StatusRole, ErrorRole,
        LlmRole
    };

    HistoryModel(Settings *settings, SecretStore *secrets, QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~HistoryModel() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString query() const;
    void setQuery(const QString &q);
    QString statusFilter() const;
    void setStatusFilter(const QString &s);
    bool favoritesOnly() const;
    void setFavoritesOnly(bool f);
    int total() const;
    bool canLoadMore() const;
    QString state() const;
    QString errorText() const;
    QString busyText() const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void copy(qlonglong id, bool raw = false);
    Q_INVOKABLE void toggleFavorite(qlonglong id);
    Q_INVOKABLE void remove(qlonglong id);
    Q_INVOKABLE void removeAll();
    /// Writes the record's text to @p fileUrl (.txt or .md).
    Q_INVOKABLE bool exportEntry(qlonglong id, const QString &fileUrl);
    /// Transcribes the recording again with another service or model.
    Q_INVOKABLE void retranscribe(qlonglong id, const QString &provider, const QString &model);
    /// Runs the text through the configured post-processing.
    Q_INVOKABLE void reprocess(qlonglong id);

Q_SIGNALS:
    void queryChanged();
    void loaded();
    void busyChanged();
    /// Short message for the window's status bar.
    void notice(const QString &message);

private Q_SLOTS:
    void onHistoryChanged();

private:
    struct Private;
    Private *d;
};

/// "File" page: transcribes a chosen or dragged file.
class FileBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(QString stage READ stage NOTIFY changed)
    Q_PROPERTY(double fraction READ fraction NOTIFY changed)
    Q_PROPERTY(QString resultText READ resultText NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
    Q_PROPERTY(bool hasTimestamps READ hasTimestamps NOTIFY changed)
public:
    FileBackend(Settings *settings, SecretStore *secrets, QObject *parent = nullptr);
    ~FileBackend() override;

    bool running() const;
    QString stage() const;
    double fraction() const;
    QString resultText() const;
    QString error() const;
    QString fileName() const;
    bool hasTimestamps() const;

    Q_INVOKABLE void start(const QString &fileUrl, const QString &provider, const QString &model);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void copy();
    /// Saves in the format of the extension (.txt, .md, .srt, .vtt).
    Q_INVOKABLE bool save(const QString &fileUrl);

Q_SIGNALS:
    void changed();

private:
    struct Private;
    Private *d;
};

/// "Post-processing" page: providers, keys, models, prompts and test.
class PostProcessBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList providers READ providers CONSTANT)
    Q_PROPERTY(QVariantList prompts READ prompts NOTIFY promptsChanged)
    Q_PROPERTY(QStringList models READ models NOTIFY modelsChanged)
    Q_PROPERTY(QString modelsError READ modelsError NOTIFY modelsChanged)
    Q_PROPERTY(QVariantMap testResult READ testResult NOTIFY testChanged)
    Q_PROPERTY(bool testing READ testing NOTIFY testChanged)
    Q_PROPERTY(int keysRevision READ keysRevision NOTIFY keysChanged)
    /// 0.6: the models trained for surr (catalog), with the state of the
    /// installation in Ollama, which happens in the daemon.
    Q_PROPERTY(QVariantList surrModels READ surrModels NOTIFY surrModelsChanged)
public:
    PostProcessBackend(SettingsBackend *settings, Settings *store, SecretStore *secrets, QNetworkAccessManager *nam,
                       QObject *parent = nullptr);
    ~PostProcessBackend() override;

    QVariantList providers() const;
    QVariantList prompts() const;
    QStringList models() const;
    QString modelsError() const;
    QVariantMap testResult() const;
    bool testing() const;
    int keysRevision() const;

    Q_INVOKABLE bool hasKey(const QString &provider, int revision = 0) const;
    /// Where the key in use comes from: "own" (saved here), "borrowed" (the
    /// Transcription one, from the same provider, on the official address) or "".
    Q_INVOKABLE QString keySource(const QString &provider, int revision = 0) const;
    Q_INVOKABLE void saveKey(const QString &provider, const QString &key);
    Q_INVOKABLE void clearKey(const QString &provider);
    Q_INVOKABLE void listModels(const QString &provider);
    /// Effective prompt text (the user's, if any; otherwise the factory one).
    Q_INVOKABLE QString promptText(const QString &id) const;
    /// Saves the user's prompt right away (like the keys, outside the draft).
    Q_INVOKABLE void savePrompt(const QString &id, const QString &name, const QString &text);
    /// Restores the factory prompt (deletes the user's edit) or deletes the created one.
    Q_INVOKABLE void resetPrompt(const QString &id);
    Q_INVOKABLE void test(const QString &text);

    QVariantList surrModels() const;
    /// Asks the daemon to download the model and install it in the draft's Ollama.
    Q_INVOKABLE void installSurrModel(const QString &id);
    Q_INVOKABLE void cancelSurrModel(const QString &id);
    /// Asks the draft's Ollama which models it already has.
    Q_INVOKABLE void refreshSurrModels();

Q_SIGNALS:
    void surrModelsChanged();
    /// The requested installation finished: the page selects the model in the field.
    void surrModelInstalled(const QString &ollamaName);
    void promptsChanged();
    void modelsChanged();
    void testChanged();
    void keysChanged();
    void notice(const QString &message);

private Q_SLOTS:
    void onSurrModelState(const QString &id, const QString &state, const QString &message);
    void onSurrModelProgress(const QString &id, qlonglong done, qlonglong total);

private:
    struct Private;
    Private *d;
};

/**
 * "Transcription" page (0.8): the cloud catalog, the keys (its own or the
 * one borrowed from Post-processing), the provider's model list and the
 * services that the File and History pages offer. Model and address
 * stay in the draft (`Transcription.<id>/model` and `/baseUrl`); the keys,
 * as always, go to KWallet right away, outside Apply.
 */
class TranscriptionBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList providers READ providers CONSTANT)
    Q_PROPERTY(QStringList models READ models NOTIFY modelsChanged)
    Q_PROPERTY(QString modelsStatus READ modelsStatus NOTIFY modelsChanged)
    Q_PROPERTY(bool modelsFailed READ modelsFailed NOTIFY modelsChanged)
    Q_PROPERTY(int keysRevision READ keysRevision NOTIFY keysChanged)
public:
    TranscriptionBackend(SettingsBackend *settings, Settings *store, SecretStore *secrets,
                         QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~TranscriptionBackend() override;

    QVariantList providers() const;
    QStringList models() const;
    QString modelsStatus() const;
    bool modelsFailed() const;
    int keysRevision() const;

    /// Where the key of @p provider comes from: "own", "env", "borrowed" or "".
    Q_INVOKABLE QString keySource(const QString &provider, int revision = 0) const;
    Q_INVOKABLE void saveKey(const QString &provider, const QString &key);
    Q_INVOKABLE void clearKey(const QString &provider);
    /// Asks the provider for the model list, with the draft's address.
    Q_INVOKABLE void listModels(const QString &provider);
    /// The model's note in the catalog and the shutdown notice, if any.
    Q_INVOKABLE QString modelNote(const QString &provider, const QString &model) const;
    /// Where the audio goes, told by the address (the custom ones).
    Q_INVOKABLE QString privacyFor(const QString &provider, const QString &baseUrl) const;
    /// "local" and the cloud providers already configured (the active one first),
    /// for the File and History pages.
    Q_INVOKABLE QVariantList serviceOptions(int revision = 0) const;

Q_SIGNALS:
    void modelsChanged();
    void keysChanged();

private:
    struct Private;
    Private *d;
};

} // namespace surr
