#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

namespace surr {

/// Um registro do histórico (Apêndice D do plano 0.2, versão 1 do esquema).
struct HistoryEntry {
    qint64 id = 0;
    QDateTime createdAt;          ///< UTC; formatada só na exibição
    QString source = QStringLiteral("dictation"); ///< `dictation` ou `file`
    QString sourceName;           ///< nome do arquivo, quando `file`
    QString rawText;              ///< o que o modelo devolveu
    QString finalText;            ///< o que foi entregue
    bool postProcessed = false;
    QString promptName;
    QString llmProvider;
    QString llmModel;
    QString provider;             ///< serviço de transcrição (`groq`, `cepify`, `local`)
    QString model;
    QString language;
    qint64 durationMs = 0;        ///< duração do áudio
    qint64 speechMs = -1;         ///< fala medida pelo VAD; −1 = não medida
    qint64 latencyMs = 0;
    QString audioFile;            ///< nome relativo à pasta de gravações; vazio = sem áudio
    bool favorite = false;
    QString status = QStringLiteral("ok"); ///< `ok`, `failed` ou `no_speech`
    QString error;                ///< mensagem para o usuário, quando `failed`
};

/// Filtro da lista.
struct HistoryFilter {
    QString query;          ///< busca em texto bruto e final, sem acento e sem caixa
    QString status;         ///< vazio = todos
    QString source;         ///< vazio = todos
    bool favoritesOnly = false;
};

/// O que a limpeza fez.
struct RetentionReport {
    int textsRemoved = 0;
    int audiosRemoved = 0;
    qint64 audioBytesFreed = 0;
};

/**
 * O histórico em SQLite (`~/.local/share/surr/history.sqlite3`) e as gravações
 * (`~/.local/share/surr/recordings/`).
 *
 * Regras (F6.1–F6.2 do plano 0.2):
 *  - esquema versionado por `PRAGMA user_version`; migração em ordem, numa
 *    transação; banco de versão **futura** é aberto só para leitura, para uma
 *    0.2 nunca estragar o banco de uma versão mais nova;
 *  - modo WAL e `busy_timeout` de 5 s: o daemon grava e a janela lê ao mesmo
 *    tempo;
 *  - consultas sempre parametrizadas;
 *  - banco e gravações com permissão `0600`, pastas `0700`: é a voz do usuário;
 *  - retenção do áudio separada da do texto; favoritos nunca são apagados pela
 *    limpeza.
 *
 * Cada instância abre a sua própria conexão (nome único). Erros nunca
 * derrubam quem chama: as funções devolvem falso/vazio e o motivo fica em
 * `lastError()` (técnico, sem texto ditado).
 */
class HistoryStore : public QObject
{
    Q_OBJECT
public:
    static constexpr int kSchemaVersion = 1;

    explicit HistoryStore(QObject *parent = nullptr);
    ~HistoryStore() override;

    /// `~/.local/share/surr`.
    static QString defaultDirectory();
    /// Nome do banco dentro da pasta (`history.sqlite3`; o WAL e o SHM ao lado).
    static QString databaseFileName();
    /// A versão do esquema gravada no banco em @p path, sem criar, migrar nem
    /// mudar nada; −1 se não existir ou não der para ler. A atualização (0.9)
    /// usa para saber se a versão nova migrou o banco antes de uma volta.
    static int schemaVersionAt(const QString &path);

    /// Abre (e cria ou migra) o banco em @p directory. Falso se não deu.
    bool open(const QString &directory = defaultDirectory());
    bool isOpen() const;
    /// Aberto só para leitura (versão futura do esquema, ou arquivo sem escrita).
    bool isReadOnly() const;
    int schemaVersion() const;
    QString lastError() const;
    QString databasePath() const;
    QString recordingsDirectory() const;

    /// Grava um registro novo; devolve o id (0 em erro).
    qint64 insert(const HistoryEntry &entry);
    bool update(const HistoryEntry &entry);
    HistoryEntry get(qint64 id) const;
    QList<HistoryEntry> list(const HistoryFilter &filter, int offset, int limit) const;
    int count(const HistoryFilter &filter) const;
    /// O último ditado (origem `dictation`) com situação `ok`, ou um vazio.
    HistoryEntry lastOk() const;
    bool setFavorite(qint64 id, bool favorite);
    /// Apaga o registro e a gravação dele.
    bool remove(qint64 id);
    /// Apaga tudo (registros e gravações).
    bool removeAll();

    /// Move (ou copia) @p wavPath para a pasta de gravações, com nome
    /// derivado da data, e devolve o nome relativo; vazio em erro.
    QString adoptRecording(const QString &wavPath, const QDateTime &when);
    /// Caminho absoluto de uma gravação do histórico.
    QString recordingPath(const QString &audioFile) const;

    /// Aplica a retenção em relação a @p now. Dias 0 e teto 0 = sem limite.
    RetentionReport applyRetention(const QDateTime &now, int textRetentionDays, int audioRetentionDays,
                                   qint64 audioMaxBytes);

private:
    bool migrate(int from);

    struct Private;
    Private *d;
};

} // namespace surr
