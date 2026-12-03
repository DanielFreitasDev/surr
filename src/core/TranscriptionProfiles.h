#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace surr {

/**
 * Um provedor de transcrição da nuvem, como o catálogo o descreve.
 *
 * O código conhece dois dialetos; todo o resto que muda de um provedor para
 * outro (endereço, caminho, cabeçalho da chave, nome dos campos, Vocabulário,
 * limites, modelos) é dado, em `catalog/transcription.json`. Provedor novo que
 * fala um dos dois dialetos é só uma entrada lá. Cada entrada foi conferida na
 * documentação oficial do provedor (data em `verified`, fontes no tópico
 * `reference-provedores-de-transcricao` de `docs/learning/`).
 */
struct TranscriptionProfile {
    /// Como o pedido é montado.
    enum class Dialect {
        Multipart, ///< formulário com arquivo, como o `/audio/transcriptions` da OpenAI
        Deepgram,  ///< áudio cru no corpo, parâmetros na URL (`/v1/listen`)
    };
    /// Onde vai a chave.
    enum class Auth {
        Bearer, ///< `Authorization: Bearer <chave>`
        Token,  ///< `Authorization: Token <chave>` (Deepgram)
        Header, ///< cabeçalho próprio, em `authHeader` (ElevenLabs: `xi-api-key`)
    };
    /// Como o Vocabulário vai.
    enum class Vocabulary {
        None,
        Prompt,   ///< texto em `prompt`, com ponto final (medido na Groq com "GETRAN")
        Hotwords, ///< texto em `hotwords`, sem ponto final (servidor próprio)
        TermList, ///< um campo (ou parâmetro) por termo, em `vocabularyField`
    };

    /// Um modelo do catálogo. O formato do pedido pode mudar por modelo: o
    /// `gpt-transcribe` da OpenAI troca `language` por `languages[]` e recebe
    /// termos em `keywords[]`. Sem sobreposição, vale o do provedor.
    struct Model {
        QString id;
        QString note;    ///< frase curta para a tela
        QString retires; ///< data (AAAA-MM-DD) em que o fornecedor desliga o modelo
        bool overridesLanguage = false;
        QString languageField;
        bool overridesVocabulary = false;
        Vocabulary vocabulary = Vocabulary::None;
        QString vocabularyField;
        bool overridesTemperature = false;
        bool temperature = false;
    };

    QString id;
    QString name;
    QString description;
    QString privacy;        ///< aviso a mais (o OpenRouter é um intermediário)
    QString vocabularyNote; ///< custo do Vocabulário, quando o provedor cobra por ele
    Dialect dialect = Dialect::Multipart;
    QString baseUrl;        ///< vazio nos personalizados: o usuário digita
    QString path;
    bool custom = false;    ///< endereço digitado pelo usuário
    bool needsKey = true;
    Auth auth = Auth::Bearer;
    QByteArray authHeader;
    QString keyUrl;
    QString keyHint;
    /// Perfil do pós-processamento que usa a mesma chave (chave emprestada).
    QString sharesKeyWith;
    QList<QPair<QByteArray, QByteArray>> headers;
    qint64 maxUploadBytes = 25LL * 1024 * 1024;
    QString modelField = QStringLiteral("model");
    QString languageField;  ///< vazio = o idioma não vai
    Vocabulary vocabulary = Vocabulary::None;
    QString vocabularyField;
    int vocabularyMax = 100;
    int termMaxChars = 0;   ///< 0 = sem limite
    int termMaxWords = 0;   ///< 0 = sem limite (a ElevenLabs recusa termo com mais de 5 palavras)
    bool temperature = false;
    QString responseFormat; ///< vazio = o campo não vai
    QList<QPair<QString, QString>> extra;
    /// Campos que só fazem sentido com o idioma (a formatação de números da xAI).
    QList<QPair<QString, QString>> extraWithLanguage;
    QString modelsPath;     ///< vazio = o provedor não lista modelos
    QString modelsFilter;   ///< expressão regular, sem caixa; vazio = todos
    QString defaultModel;
    QList<Model> models;

    /// A entrada de @p model no catálogo: pelo id exato ou por um sufixo de
    /// versão (`gpt-transcribe-2026-11-01` casa com `gpt-transcribe`).
    const Model *findModel(const QString &model) const;
    /// O perfil com as sobreposições de @p model aplicadas.
    TranscriptionProfile forModel(const QString &model) const;
};

namespace TranscriptionProfiles {
/// O catálogo embutido no binário.
const QList<TranscriptionProfile> &all();
const TranscriptionProfile *find(const QString &id);
/// O perfil de @p id, ou um vazio com esse id, que nunca fica configurado.
TranscriptionProfile get(const QString &id);
/// Lê um catálogo. Qualquer entrada inválida invalida tudo: lista vazia e o
/// motivo em @p error (um catálogo pela metade escolheria provedor errado).
QList<TranscriptionProfile> fromJson(const QByteArray &json, QString *error = nullptr);
} // namespace TranscriptionProfiles

} // namespace surr
