#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace surr {

/// An entry of the local model catalog (Appendix A of the 0.2 plan).
struct ModelEntry {
    QString id;          ///< stable identifier, stored in the surrrc (`Local/model`)
    QString name;        ///< display text: show it through displayName()
    QString description; ///< display text: show it through displayDescription()
    QString family;      ///< whisper, parakeet, qwen3_asr…
    QString parameters;
    QString repository;  ///< organization/repository on Hugging Face
    QString revision;    ///< pinned commit (40 hex): the file never changes underneath
    QString file;
    qint64 bytes = 0;
    QString sha256;
    QString license;
    QString licenseUrl;
    QString attribution; ///< display text: show it through displayAttribution()
    QStringList languages;
    QString minEngine;
    bool isDefault = false;
    bool recommendedCpu = false;
    QJsonObject benchWer;

    /// `https://huggingface.co/<repository>/resolve/<revision>/<file>`.
    QUrl url() const;

    /// The catalog's display texts, translated into the interface language at
    /// the moment they are handed to the UI (the JSON holds the English source).
    QString displayName() const;
    QString displayDescription() const;
    QString displayAttribution() const;
};

/**
 * A post-processing model that surr installs into Ollama (0.6).
 *
 * The file follows the rules of the speech models (repository, pinned
 * revision, size and SHA-256); the recipe goes to Ollama's `/api/create`. The
 * recipe is part of the model: the surr-ditado fine-tune was measured with the
 * Gemma 4 chat format (`renderer`/`parser` gemma4), temperature 0 and a context
 * of 8192, and `ollama pull hf.co/…` delivers another format
 * (docs/plano/0.6-DOWNLOADS.md, D2).
 */
struct PostProcessModelEntry {
    QString id;          ///< stable identifier (`surr-ditado-e2b`)
    QString name;        ///< display text: show it through displayName()
    QString description; ///< display text: show it through displayDescription()
    QString ollamaName;  ///< the name created in Ollama (`surr-ditado:e2b`)
    QString repository;
    QString revision;
    QString file;
    qint64 bytes = 0;
    QString sha256;
    QString license;
    QString licenseUrl;
    QString attribution; ///< display text: show it through displayAttribution()
    QString renderer;       ///< Ollama chat format; empty = the file's own
    QString parser;
    QJsonObject parameters; ///< `temperature`, `num_ctx`…

    QUrl url() const;

    /// Translated display texts, as in ModelEntry.
    QString displayName() const;
    QString displayDescription() const;
    QString displayAttribution() const;
};

/// Translates a display text of the JSON catalogs (English source) into the
/// interface language, at call time, so a live language switch is followed.
/// Empty stays empty. The call is not visible to the string extractor: the
/// JSON texts must be fed to the translation catalogs separately.
QString translateCatalogText(const QString &text);

/**
 * Model catalog, embedded as a resource of the application.
 *
 * No address comes from outside at run time: the catalog is reviewed in the
 * repository, with a pinned revision and SHA-256. `validate()` is what the
 * `catalogo` check of verificar.sh calls — and what the daemon calls on start.
 */
class ModelCatalog
{
public:
    /// Reads the embedded catalog (`:/surr/catalog/models.json`).
    static ModelCatalog builtin();
    /// Reads from a file (tests and the `catalogo` check).
    static ModelCatalog fromFile(const QString &path, QString *error = nullptr);
    static ModelCatalog fromJson(const QByteArray &json, QString *error = nullptr);

    const QList<ModelEntry> &models() const { return m_models; }
    const ModelEntry *find(const QString &id) const;
    const ModelEntry *defaultModel() const;
    const QList<PostProcessModelEntry> &postProcessModels() const { return m_postProcess; }
    const PostProcessModelEntry *findPostProcessModel(const QString &id) const;
    QStringList allowedHosts() const { return m_hosts; }
    QString benchNote() const { return m_benchNote; }
    /// `benchNote()` translated into the interface language.
    QString displayBenchNote() const;

    /// List of problems; empty = valid catalog.
    QStringList validate() const;

    /// Is the host in the allowed list (itself or a subdomain)?
    static bool hostAllowed(const QString &host, const QStringList &allowed);
    /// Safe file name: no `/`, no `..`, not starting with a dot, `.gguf`.
    static bool safeFileName(const QString &name);
    /// The same rule with another extension (0.9: the update's `.deb`).
    static bool safeFileName(const QString &name, const QString &suffix);

private:
    QList<ModelEntry> m_models;
    QList<PostProcessModelEntry> m_postProcess;
    QStringList m_hosts;
    QString m_benchNote;
};

} // namespace surr
