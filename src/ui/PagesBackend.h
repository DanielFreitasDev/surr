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
 * Página "Modelos locais": o catálogo, o estado de cada modelo e as ações.
 * Quem baixa é o daemon (o download sobrevive ao fechamento da janela); a
 * janela só pede por D-Bus e escuta o progresso.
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
    /// Transcreve o clipe embutido com o modelo e o acelerador do rascunho.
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

/// Página "Histórico": lista paginada, busca, filtros e ações por item.
class HistoryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString statusFilter READ statusFilter WRITE setStatusFilter NOTIFY queryChanged)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY queryChanged)
    Q_PROPERTY(int total READ total NOTIFY loaded)
    Q_PROPERTY(bool canLoadMore READ canLoadMore NOTIFY loaded)
    /// `loading`, `ready`, `empty` ou `error` — os estados da página.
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
    /// Grava o texto do registro em @p fileUrl (.txt ou .md).
    Q_INVOKABLE bool exportEntry(qlonglong id, const QString &fileUrl);
    /// Transcreve de novo a gravação com outro serviço ou modelo.
    Q_INVOKABLE void retranscribe(qlonglong id, const QString &provider, const QString &model);
    /// Passa o texto pelo pós-processamento configurado.
    Q_INVOKABLE void reprocess(qlonglong id);

Q_SIGNALS:
    void queryChanged();
    void loaded();
    void busyChanged();
    /// Mensagem curta para a barra de status da janela.
    void notice(const QString &message);

private Q_SLOTS:
    void onHistoryChanged();

private:
    struct Private;
    Private *d;
};

/// Página "Arquivo": transcreve um arquivo escolhido ou arrastado.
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
    /// Salva no formato da extensão (.txt, .md, .srt, .vtt).
    Q_INVOKABLE bool save(const QString &fileUrl);

Q_SIGNALS:
    void changed();

private:
    struct Private;
    Private *d;
};

/// Página "Pós-processamento": provedores, chaves, modelos, prompts e teste.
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
    /// 0.6: os modelos treinados para o surr (catálogo), com o estado da
    /// instalação no Ollama, que acontece no daemon.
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
    /// De onde vem a chave em uso: "own" (salva aqui), "borrowed" (a da
    /// Transcrição, do mesmo provedor, no endereço oficial) ou "".
    Q_INVOKABLE QString keySource(const QString &provider, int revision = 0) const;
    Q_INVOKABLE void saveKey(const QString &provider, const QString &key);
    Q_INVOKABLE void clearKey(const QString &provider);
    Q_INVOKABLE void listModels(const QString &provider);
    /// Texto efetivo do prompt (o do usuário, se houver; senão o de fábrica).
    Q_INVOKABLE QString promptText(const QString &id) const;
    /// Grava o prompt do usuário na hora (como as chaves, fora do rascunho).
    Q_INVOKABLE void savePrompt(const QString &id, const QString &name, const QString &text);
    /// Volta o prompt de fábrica (apaga a edição do usuário) ou apaga o criado.
    Q_INVOKABLE void resetPrompt(const QString &id);
    Q_INVOKABLE void test(const QString &text);

    QVariantList surrModels() const;
    /// Pede ao daemon que baixe o modelo e o instale no Ollama do rascunho.
    Q_INVOKABLE void installSurrModel(const QString &id);
    Q_INVOKABLE void cancelSurrModel(const QString &id);
    /// Pergunta ao Ollama do rascunho quais modelos ele já tem.
    Q_INVOKABLE void refreshSurrModels();

Q_SIGNALS:
    void surrModelsChanged();
    /// A instalação pedida terminou: a página escolhe o modelo no campo.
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
 * Página "Transcrição" (0.8): o catálogo da nuvem, as chaves (a própria ou a
 * emprestada do Pós-processamento), a lista de modelos do provedor e os
 * serviços que as páginas Arquivo e Histórico oferecem. Modelo e endereço
 * ficam no rascunho (`Transcription.<id>/model` e `/baseUrl`); as chaves,
 * como sempre, vão para o KWallet na hora, fora do Aplicar.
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

    /// De onde vem a chave de @p provider: "own", "env", "borrowed" ou "".
    Q_INVOKABLE QString keySource(const QString &provider, int revision = 0) const;
    Q_INVOKABLE void saveKey(const QString &provider, const QString &key);
    Q_INVOKABLE void clearKey(const QString &provider);
    /// Pede a lista de modelos ao provedor, com o endereço do rascunho.
    Q_INVOKABLE void listModels(const QString &provider);
    /// A nota do modelo no catálogo e o aviso de desligamento, se houver.
    Q_INVOKABLE QString modelNote(const QString &provider, const QString &model) const;
    /// Para onde o áudio vai, dito pelo endereço (os personalizados).
    Q_INVOKABLE QString privacyFor(const QString &provider, const QString &baseUrl) const;
    /// "local" e os provedores da nuvem já configurados (o ativo primeiro),
    /// para as páginas Arquivo e Histórico.
    Q_INVOKABLE QVariantList serviceOptions(int revision = 0) const;

Q_SIGNALS:
    void modelsChanged();
    void keysChanged();

private:
    struct Private;
    Private *d;
};

} // namespace surr
