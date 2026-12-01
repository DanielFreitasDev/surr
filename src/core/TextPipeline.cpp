#include "TextPipeline.h"

#include "CustomWords.h"
#include "TextReplacer.h"

#include <QRegularExpression>
#include <QSet>

namespace surr::TextPipeline {

namespace {
QStringList termsOf(const QString &vocabulary, const QString &customWords)
{
    QStringList terms;
    for (const QString &chunk : {vocabulary, customWords}) {
        for (QString t : chunk.split(QRegularExpression(QStringLiteral("[,\\n]")), Qt::SkipEmptyParts)) {
            t = t.trimmed();
            if (!t.isEmpty()) {
                terms << t;
            }
        }
    }
    return terms;
}

QStringList words(const QString &text)
{
    QStringList out;
    for (const QString &w : text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts)) {
        const QString k = CustomWords::comparisonKey(w);
        if (!k.isEmpty()) {
            out << k;
        }
    }
    return out;
}
} // namespace

bool isVocabularyEcho(const QString &text, const QStringList &terms)
{
    if (terms.size() < 3) {
        return false;
    }
    const QStringList textWords = words(text);
    if (textWords.isEmpty()) {
        return false;
    }
    // Quantos termos aparecem na ordem cadastrada, e quantas palavras do
    // texto eles cobrem.
    int found = 0;
    int covered = 0;
    int pos = 0;
    for (const QString &term : terms) {
        const QStringList tw = words(term);
        if (tw.isEmpty()) {
            continue;
        }
        for (int i = pos; i + tw.size() <= textWords.size(); ++i) {
            if (textWords.mid(i, tw.size()) == tw) {
                ++found;
                covered += int(tw.size());
                pos = i + int(tw.size());
                break;
            }
        }
    }
    return found >= 3 && double(covered) / textWords.size() >= 0.75;
}

bool isPhantomPhrase(const QString &text, qint64 speechMs)
{
    if (speechMs >= 600) {
        return false;
    }
    // Normaliza: minúsculas, sem pontuação nas pontas, espaços simples.
    QString t = text.toLower().simplified();
    t.remove(QRegularExpression(QStringLiteral("^[\\s\\p{P}]+|[\\s\\p{P}]+$")));
    static const QSet<QString> phantoms{
        QStringLiteral("legendas pela comunidade amara.org"),
        QStringLiteral("legendas por"),
        QStringLiteral("obrigado por assistir"),
        QStringLiteral("obrigada por assistir"),
        QStringLiteral("tchau"),
        QStringLiteral("tchau tchau"),
        QStringLiteral("tchau, tchau"),
        QString::fromUtf8("até a próxima"),
        QStringLiteral("inscreva-se no canal"),
        QStringLiteral("thank you"),
        QStringLiteral("thanks for watching"),
        QStringLiteral("subtitles by"),
    };
    if (phantoms.contains(t) || t.startsWith(QStringLiteral("legendas por")) || t.startsWith(QStringLiteral("subtitles by"))) {
        return true;
    }
    // Só notas musicais e colchetes ("♪", "[Música]", "(risos)").
    QString rest = text;
    rest.remove(QRegularExpression(QStringLiteral("\\[[^\\]]*\\]|\\([^)]*\\)|[♪♫\\s\\p{P}]")));
    return rest.isEmpty() && !text.trimmed().isEmpty();
}

QString removeFillers(const QString &text)
{
    // Só não-palavras. "é", "né", "então", "ah" e "há" são português de
    // verdade e ficam; "hã", "ahn", "hum", "hmm", "éé" saem.
    static const QRegularExpression fillers(QString::fromUtf8(
        "(?<![\\p{L}\\p{N}])(hã+|ã+h|a+h+n+|hu+m+|h+m+|m{2,}|é{2,}|e{2,}h*|eh{2,}|uhm+|uh+|ah{2,})(?![\\p{L}\\p{N}])"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    QString out = text;
    out.replace(fillers, QString());
    // Três ou mais repetições idênticas e seguidas viram uma ("que que que").
    static const QRegularExpression repeats(QStringLiteral("(?<![\\p{L}\\p{N}])(\\p{L}+)(?:[\\s,]+\\1(?![\\p{L}\\p{N}])){2,}"),
                                            QRegularExpression::CaseInsensitiveOption
                                                | QRegularExpression::UseUnicodePropertiesOption);
    out.replace(repeats, QStringLiteral("\\1"));
    // Limpa o que a remoção deixou: vírgulas órfãs e espaços dobrados.
    out.replace(QRegularExpression(QStringLiteral("\\s*,\\s*(,\\s*)+")), QStringLiteral(", "));
    out.replace(QRegularExpression(QStringLiteral("^[\\s,]+|[\\s,]+$")), QString());
    out.replace(QRegularExpression(QStringLiteral("\\s+([,.!?;:])")), QStringLiteral("\\1"));
    out.replace(QRegularExpression(QStringLiteral("[ \\t]{2,}")), QStringLiteral(" "));
    // Primeira letra maiúscula de novo, se a hesitação era o começo da frase.
    if (!out.isEmpty() && !text.isEmpty() && text.at(0).isUpper() && out.at(0).isLower()) {
        out[0] = out.at(0).toUpper();
    }
    return out;
}

TextOutcome process(const QString &raw, const TextContext &context)
{
    TextOutcome out;
    const QStringList terms = termsOf(context.vocabulary, context.customWords);
    // 1. Guardas: texto inventado vira "sem fala", com o áudio guardado.
    if (isVocabularyEcho(raw, terms)) {
        out.noSpeech = true;
        out.reason = QStringLiteral("eco do vocabulário");
        return out;
    }
    if (isPhantomPhrase(raw, context.speechMs)) {
        out.noSpeech = true;
        out.reason = QStringLiteral("frase-fantasma");
        return out;
    }
    QString text = raw;
    // 2. Hesitações.
    if (context.removeFillers) {
        text = removeFillers(text);
    }
    // 3. Palavras personalizadas (sem efeito com a lista vazia).
    text = CustomWords(context.customWords, context.customWordsThreshold).apply(text);
    // 4. Substituições exatas, como sempre.
    text = TextReplacer(context.replacements).apply(text);
    out.text = text;
    return out;
}

QString afterPostProcess(const QString &text, const TextContext &context)
{
    // As palavras personalizadas também: o LLM pode reescrever um termo de um
    // jeito que nenhuma substituição prevê ("Renavi", "G-Trans").
    const QString words = CustomWords(context.customWords, context.customWordsThreshold).apply(text);
    return TextReplacer(context.replacements).apply(words);
}

QStringList fixedTerms(const QString &vocabulary, const QString &customWords)
{
    QStringList out;
    for (const QString &t : termsOf(vocabulary, customWords)) {
        if (!out.contains(t, Qt::CaseInsensitive)) {
            out << t;
        }
    }
    return out;
}

QString withTrailingSpace(const QString &text, bool enabled)
{
    if (!enabled || text.isEmpty() || text.back().isSpace()) {
        return text;
    }
    return text + QLatin1Char(' ');
}

} // namespace surr::TextPipeline
