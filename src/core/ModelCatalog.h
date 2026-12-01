#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace surr {

/// Uma entrada do catálogo de modelos locais (Apêndice A do plano 0.2).
struct ModelEntry {
    QString id;          ///< identificador estável, gravado no surrrc (`Local/model`)
    QString name;
    QString description;
    QString family;      ///< whisper, parakeet, qwen3_asr…
    QString parameters;
    QString repository;  ///< organização/repositório no Hugging Face
    QString revision;    ///< commit fixo (40 hex): o arquivo nunca muda por baixo
    QString file;
    qint64 bytes = 0;
    QString sha256;
    QString license;
    QString licenseUrl;
    QString attribution;
    QStringList languages;
    QString minEngine;
    bool isDefault = false;
    bool recommendedCpu = false;
    QJsonObject benchWer;

    /// `https://huggingface.co/<repositório>/resolve/<revisão>/<arquivo>`.
    QUrl url() const;
};

/**
 * Catálogo de modelos, embutido como recurso do aplicativo.
 *
 * Nenhum endereço vem de fora em tempo de execução: o catálogo é revisado no
 * repositório, com revisão e SHA-256 fixos. `validate()` é o que o check
 * `catalogo` do verificar.sh chama — e o que o daemon chama ao subir.
 */
class ModelCatalog
{
public:
    /// Lê o catálogo embutido (`:/surr/catalog/models.json`).
    static ModelCatalog builtin();
    /// Lê de um arquivo (testes e o check `catalogo`).
    static ModelCatalog fromFile(const QString &path, QString *error = nullptr);
    static ModelCatalog fromJson(const QByteArray &json, QString *error = nullptr);

    const QList<ModelEntry> &models() const { return m_models; }
    const ModelEntry *find(const QString &id) const;
    const ModelEntry *defaultModel() const;
    QStringList allowedHosts() const { return m_hosts; }
    QString benchNote() const { return m_benchNote; }

    /// Lista de problemas; vazia = catálogo válido.
    QStringList validate() const;

    /// O host está na lista permitida (ele mesmo ou subdomínio)?
    static bool hostAllowed(const QString &host, const QStringList &allowed);
    /// Nome de arquivo seguro: sem `/`, sem `..`, sem começar com ponto, `.gguf`.
    static bool safeFileName(const QString &name);

private:
    QList<ModelEntry> m_models;
    QStringList m_hosts;
    QString m_benchNote;
};

} // namespace surr
