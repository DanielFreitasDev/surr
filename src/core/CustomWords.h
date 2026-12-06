#pragma once

#include <QString>
#include <QStringList>

namespace surr {

/**
 * Custom words, made for Portuguese (decision D9 and Appendix F.9 of the 0.2
 * plan).
 *
 * Handy only compares ASCII words and uses English phonetics: "Itaú", "João"
 * and "órgão" are silently ignored. Here the comparison ignores accents and
 * case, using edit distance (Damerau-Levenshtein) and a Portuguese phonetic
 * key, over spans of 1 to 3 words that do not cross punctuation.
 *
 * The design is conservative: when in doubt, it does not replace. A fixed set
 * of cases (tests/TextPipelineTest.cpp) holds the ones that must be replaced
 * and the ones that **must not** change; the goal is zero false positives.
 */
class CustomWords
{
public:
    /// One word or phrase per line; empty lines and extra spaces are
    /// ignored.
    explicit CustomWords(const QString &list = QString(), double threshold = 0.18);

    bool isEmpty() const { return m_entries.isEmpty(); }
    QStringList terms() const;
    /// Applies the approximate correction. With no registered words, it returns
    /// the text untouched.
    QString apply(const QString &text) const;

    // --- exposed for the tests ---
    /// NFD, no marks, lowercase, letters and digits only.
    static QString comparisonKey(const QString &text);
    /// Portuguese phonetic key (rules in order; F.9 item 2).
    static QString phoneticKey(const QString &text);
    /// Damerau-Levenshtein distance (an adjacent transposition counts 1).
    static int editDistance(const QString &a, const QString &b);
    /// Score of a span against a registered form; lower is better.
    static double score(const QString &candidate, const QString &target);
    static bool isCommonWord(const QString &word);

private:
    struct Entry {
        QString form;     ///< exactly as it was registered
        QString key;
        QString phonetic;
    };
    QList<Entry> m_entries;
    double m_threshold;
};

} // namespace surr
