#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace surr {

/**
 * A cloud transcription provider, as the catalog describes it.
 *
 * The code knows two dialects; everything else that changes from one provider
 * to another (address, path, key header, field names, Vocabulary, limits,
 * models) is data, in `catalog/transcription.json`. A new provider that speaks
 * one of the two dialects is just an entry there. Each entry was checked
 * against the provider's official documentation (date in `verified`, sources
 * in the `reference-provedores-de-transcricao` topic of `docs/learning/`).
 */
struct TranscriptionProfile {
    /// How the request is built.
    enum class Dialect {
        Multipart, ///< form with a file, like OpenAI's `/audio/transcriptions`
        Deepgram,  ///< raw audio in the body, parameters in the URL (`/v1/listen`)
    };
    /// Where the key goes.
    enum class Auth {
        Bearer, ///< `Authorization: Bearer <chave>`
        Token,  ///< `Authorization: Token <chave>` (Deepgram)
        Header, ///< its own header, in `authHeader` (ElevenLabs: `xi-api-key`)
    };
    /// How the Vocabulary is sent.
    enum class Vocabulary {
        None,
        Prompt,   ///< text in `prompt`, with a final period (measured on Groq with "GETRAN")
        Hotwords, ///< text in `hotwords`, with no final period (own server)
        TermList, ///< one field (or parameter) per term, in `vocabularyField`
    };

    /// A catalog model. The request format can change per model: OpenAI's
    /// `gpt-transcribe` swaps `language` for `languages[]` and takes terms in
    /// `keywords[]`. Without an override, the provider's own applies.
    struct Model {
        QString id;
        QString note;    ///< short sentence for the screen (display text: use displayNote())
        QString retires; ///< date (YYYY-MM-DD) on which the vendor retires the model
        bool overridesLanguage = false;
        QString languageField;
        bool overridesVocabulary = false;
        Vocabulary vocabulary = Vocabulary::None;
        QString vocabularyField;
        bool overridesTemperature = false;
        bool temperature = false;

        /// `note` translated into the interface language.
        QString displayNote() const;
    };

    QString id;
    QString name;           ///< display text: use displayName()
    QString description;    ///< display text: use displayDescription()
    QString privacy;        ///< extra notice (OpenRouter is an intermediary); display text
    QString vocabularyNote; ///< cost of the Vocabulary, when the provider charges for it; display text
    Dialect dialect = Dialect::Multipart;
    QString baseUrl;        ///< empty in custom ones: the user types it
    QString path;
    bool custom = false;    ///< address typed by the user
    bool needsKey = true;
    Auth auth = Auth::Bearer;
    QByteArray authHeader;
    QString keyUrl;
    QString keyHint;
    /// Post-processing profile that uses the same key (borrowed key).
    QString sharesKeyWith;
    QList<QPair<QByteArray, QByteArray>> headers;
    qint64 maxUploadBytes = 25LL * 1024 * 1024;
    QString modelField = QStringLiteral("model");
    QString languageField;  ///< empty = the language is not sent
    Vocabulary vocabulary = Vocabulary::None;
    QString vocabularyField;
    int vocabularyMax = 100;
    int termMaxChars = 0;   ///< 0 = no limit
    int termMaxWords = 0;   ///< 0 = no limit (ElevenLabs rejects a term with more than 5 words)
    bool temperature = false;
    QString responseFormat; ///< empty = the field is not sent
    QList<QPair<QString, QString>> extra;
    /// Fields that only make sense with the language (xAI's number formatting).
    QList<QPair<QString, QString>> extraWithLanguage;
    QString modelsPath;     ///< empty = the provider does not list models
    QString modelsFilter;   ///< case-insensitive regular expression; empty = all
    QString defaultModel;
    QList<Model> models;

    /// The catalog entry of @p model: by exact id or by a version suffix
    /// (`gpt-transcribe-2026-11-01` matches `gpt-transcribe`).
    const Model *findModel(const QString &model) const;
    /// The profile with the overrides of @p model applied.
    TranscriptionProfile forModel(const QString &model) const;

    /// The catalog's display texts, translated into the interface language at
    /// the moment they are handed to the UI (the JSON holds the English source).
    QString displayName() const;
    QString displayDescription() const;
    QString displayPrivacy() const;
    QString displayVocabularyNote() const;
};

namespace TranscriptionProfiles {
/// The catalog embedded in the binary.
const QList<TranscriptionProfile> &all();
const TranscriptionProfile *find(const QString &id);
/// The profile of @p id, or an empty one with that id, which is never configured.
TranscriptionProfile get(const QString &id);
/// Reads a catalog. Any invalid entry invalidates everything: an empty list and
/// the reason in @p error (a half catalog would pick the wrong provider).
QList<TranscriptionProfile> fromJson(const QByteArray &json, QString *error = nullptr);
} // namespace TranscriptionProfiles

} // namespace surr
