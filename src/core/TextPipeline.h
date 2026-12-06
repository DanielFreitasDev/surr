#pragma once

#include <QString>
#include <QStringList>

namespace surr {

/// What the text stages need to know about the cycle.
struct TextContext {
    QString vocabulary;      ///< the "Vocabulary" field (what goes as prompt/hotwords)
    QString customWords;     ///< custom words, one per line
    double customWordsThreshold = 0.18;
    bool removeFillers = false;
    QString replacements;    ///< TextReplacer rules ("a, b = C")
    qint64 speechMs = -1;    ///< speech measured by the VAD; −1 = VAD off
};

struct TextOutcome {
    QString text;
    /// The guard concluded the text was made up (vocabulary echo,
    /// phantom phrase): the cycle becomes "no speech".
    bool noSpeech = false;
    QString reason;          ///< technical, for the log (without the text)
};

/**
 * The text stages of the cycle, in fixed order (Appendix F.4, step 5):
 *
 *   guards → fillers (if enabled) → custom words → replacements
 *
 * After post-processing, the custom words and the replacements run again
 * (`afterPostProcess`): the user's spelling guarantee also holds for what the
 * LLM returns.
 */
namespace TextPipeline {

TextOutcome process(const QString &raw, const TextContext &context);
QString afterPostProcess(const QString &text, const TextContext &context);
/// The user's fixed-spelling terms: Vocabulary (comma-separated) and custom
/// words (one per line), without duplicates, in the registered order. This is
/// what post-processing sends to the LLM as fixed spelling.
QStringList fixedTerms(const QString &vocabulary, const QString &customWords);

/// Echo guard: the output has 3 or more vocabulary terms, in the same order,
/// covering 75% or more of the words (F.10).
bool isVocabularyEcho(const QString &text, const QStringList &terms);
/// Whisper phantom phrase, only when the VAD measured less than 600 ms of
/// speech (or is off) (F.10).
bool isPhantomPhrase(const QString &text, qint64 speechMs);
/// Removes hesitations ("hã", "ahn", "hum", "éé…") and collapses three or more
/// consecutive repetitions of the same word. Never touches "é", "né" or "então".
QString removeFillers(const QString &text);
/// "Trailing space" option (F10.3): appends a space to join the next
/// dictation, unless the text is empty or already ends in a space or line
/// break.
QString withTrailingSpace(const QString &text, bool enabled);

} // namespace TextPipeline
} // namespace surr
