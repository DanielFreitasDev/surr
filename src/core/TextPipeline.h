#pragma once

#include <QString>
#include <QStringList>

namespace surr {

/// O que as etapas de texto precisam saber do ciclo.
struct TextContext {
    QString vocabulary;      ///< o campo "Vocabulário" (o que vai como prompt/hotwords)
    QString customWords;     ///< palavras personalizadas, uma por linha
    double customWordsThreshold = 0.18;
    bool removeFillers = false;
    QString replacements;    ///< regras do TextReplacer ("a, b = C")
    qint64 speechMs = -1;    ///< fala medida pelo VAD; −1 = VAD desligado
};

struct TextOutcome {
    QString text;
    /// A guarda concluiu que o texto foi inventado (eco do vocabulário,
    /// frase-fantasma): o ciclo vira "sem fala".
    bool noSpeech = false;
    QString reason;          ///< técnico, para log (sem o texto)
};

/**
 * As etapas de texto do ciclo, em ordem fixa (Apêndice F.4, passo 5):
 *
 *   guardas → hesitações (se ligado) → palavras personalizadas → substituições
 *
 * Depois do pós-processamento, as palavras personalizadas e as substituições
 * rodam de novo (`afterPostProcess`): a garantia de grafia do usuário vale
 * também para o que o LLM devolve.
 */
namespace TextPipeline {

TextOutcome process(const QString &raw, const TextContext &context);
QString afterPostProcess(const QString &text, const TextContext &context);
/// Os termos de grafia fixa do usuário: Vocabulário (por vírgula) e palavras
/// personalizadas (por linha), sem repetidos, na ordem cadastrada. É o que o
/// pós-processamento manda ao LLM como grafia fixa.
QStringList fixedTerms(const QString &vocabulary, const QString &customWords);

/// Guarda de eco: a saída tem 3 ou mais termos do vocabulário, na mesma
/// ordem, cobrindo 75% ou mais das palavras (F.10).
bool isVocabularyEcho(const QString &text, const QStringList &terms);
/// Frase-fantasma do Whisper, só quando o VAD mediu menos de 600 ms de fala
/// (ou está desligado) (F.10).
bool isPhantomPhrase(const QString &text, qint64 speechMs);
/// Remove hesitações ("hã", "ahn", "hum", "éé…") e colapsa três ou mais
/// repetições seguidas da mesma palavra. Nunca toca em "é", "né" ou "então".
QString removeFillers(const QString &text);
/// Opção "espaço ao final" (F10.3): acrescenta um espaço para emendar o
/// próximo ditado, a menos que o texto esteja vazio ou já termine em espaço
/// ou quebra de linha.
QString withTrailingSpace(const QString &text, bool enabled);

} // namespace TextPipeline
} // namespace surr
