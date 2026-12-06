#pragma once

#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace surr {

/**
 * Fixes spellings that Whisper gets wrong, after the transcription.
 *
 * It exists because the `prompt` only influences the model, it does not
 * guarantee anything. Measured with the word "GETRAN" on Groq
 * (whisper-large-v3-turbo): without a prompt it came out "Getran"; with the
 * prompt "GETRAN" it came out "GTRAN"; with "GETRAN." it got it right; with
 * "GETRAN, Cepify, Fortaleza." it came out "G-TRAN". The replacement gives
 * the same result every time.
 *
 * One rule per line, variants on the left and the correct form on the right:
 *
 *     G-Tran, GTRAN, Getran = GETRAN
 *
 * Matches whole words only and ignores case ("gtran" becomes "GETRAN", but
 * "gtransporte" stays as it is). A line without `=` or without a left side is
 * ignored: a badly written rule must not spoil the dictation.
 */
class TextReplacer
{
public:
    /// A valid rule: the variants as written and the correct form.
    struct Correction {
        QStringList variants;
        QString replacement;
    };
    /// The valid rules of the text, in order; badly written ones are left out.
    /// This is what the constructor applies and what post-processing shows to
    /// the LLM.
    static QList<Correction> corrections(const QString &rules);

    TextReplacer() = default;
    explicit TextReplacer(const QString &rules);

    QString apply(const QString &text) const;
    bool isEmpty() const { return m_rules.isEmpty(); }

private:
    struct Rule {
        QRegularExpression pattern;
        QString replacement;
    };
    QList<Rule> m_rules;
};

} // namespace surr
