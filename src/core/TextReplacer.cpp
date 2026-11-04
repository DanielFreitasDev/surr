#include "TextReplacer.h"

#include <QStringList>
#include <algorithm>

namespace surr {

TextReplacer::TextReplacer(const QString &rules)
{
    const QStringList lines = rules.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const qsizetype eq = line.lastIndexOf(QLatin1Char('='));
        if (eq <= 0) {
            continue;
        }
        const QString replacement = line.mid(eq + 1).trimmed();
        if (replacement.isEmpty()) {
            continue;
        }
        QStringList variants;
        for (const QString &v : line.left(eq).split(QLatin1Char(','))) {
            const QString t = v.trimmed();
            if (!t.isEmpty()) {
                variants.append(QRegularExpression::escape(t));
            }
        }
        if (variants.isEmpty()) {
            continue;
        }
        // A mais longa primeiro: "G-TRAN" precisa ganhar de um "G" que
        // alguém ponha na mesma regra.
        std::sort(variants.begin(), variants.end(),
                  [](const QString &a, const QString &b) { return a.size() > b.size(); });
        // Fronteira por letra/dígito, não \b: \b falha com variante que
        // começa ou termina em hífen ou ponto.
        const QString pattern = QStringLiteral("(?<![\\p{L}\\p{N}_])(?:%1)(?![\\p{L}\\p{N}_])")
                                    .arg(variants.join(QLatin1Char('|')));
        Rule rule{QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption
                                                  | QRegularExpression::UseUnicodePropertiesOption),
                  replacement};
        if (rule.pattern.isValid()) {
            m_rules.append(rule);
        }
    }
}

QString TextReplacer::apply(const QString &text) const
{
    QString out = text;
    for (const Rule &rule : m_rules) {
        out.replace(rule.pattern, rule.replacement);
    }
    return out;
}

} // namespace surr
