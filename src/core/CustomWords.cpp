#include "CustomWords.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace surr {

namespace {

/// Common Portuguese words: on their own, they are never candidates (F.9,
/// guard 6). This is what keeps "para" from becoming "Pará" or "como" from
/// becoming "Coma".
const QSet<QString> &commonWords()
{
    static const QSet<QString> words = [] {
        const char *list[] = {
            "a", "o", "e", "é", "de", "do", "da", "dos", "das", "que", "não", "nao", "para", "pra", "com", "uma",
            "um", "uns", "umas", "os", "as", "no", "na", "nos", "nas", "em", "por", "pelo", "pela", "pelos",
            "pelas", "se", "mais", "mas", "como", "ao", "aos", "à", "às", "ele", "ela", "eles", "elas", "eu",
            "tu", "você", "voce", "vocês", "nós", "isso", "isto", "esse", "essa", "este", "esta", "aquele",
            "aquela", "ser", "estar", "ter", "fazer", "foi", "era", "são", "sao", "está", "esta", "estão", "tem",
            "têm", "tinha", "vai", "vou", "vamos", "ir", "já", "ja", "também", "tambem", "quando", "onde",
            "porque", "porquê", "qual", "quais", "quem", "muito", "muita", "pouco", "bem", "mal", "sim", "só",
            "so", "ainda", "depois", "antes", "agora", "hoje", "ontem", "amanhã", "aqui", "ali", "lá", "la",
            "então", "entao", "sobre", "entre", "até", "ate", "sem", "sob", "seu", "sua", "seus", "suas", "meu",
            "minha", "meus", "minhas", "nosso", "nossa", "dele", "dela", "deles", "delas", "num", "numa", "outro",
            "outra", "todo", "toda", "todos", "todas", "tudo", "nada", "algo", "alguém", "ninguém", "cada",
            "mesmo", "mesma", "tem", "ver", "dar", "dia", "vez", "vezes", "ano", "anos", "casa", "coisa", "coisas",
            "parte", "tempo", "lugar", "forma", "caso", "nome", "pode", "podem", "deve", "devem", "faz", "fez",
            "disse", "dizer", "sabe", "saber", "quer", "querer", "acho", "achar", "olha", "olhar", "fala",
            "falar", "falou", "certo", "certa", "novo", "nova", "grande", "primeiro", "primeira", "último",
            "última", "logo", "então", "assim", "aí", "ai", "né", "ne", "tá", "ta", "ok", "oi", "olá", "ola",
            "tchau", "obrigado", "obrigada", "favor", "bom", "boa", "dois", "duas", "três", "tres", "quatro",
            "cinco", "seis", "sete", "oito", "nove", "dez", "cem", "mil", "você", "senhor", "senhora", "gente",
            "trabalho", "sistema", "dado", "dados", "projeto", "código", "codigo", "teste", "texto", "arquivo",
            "plano", "versão", "versao", "área", "area", "ponto", "linha", "tela", "página", "pagina", "usar",
            "uso", "usa", "fica", "ficar", "ficou", "volta", "voltar", "passa", "passar", "precisa", "precisar",
            "preciso", "manda", "mandar", "mandou", "pegar", "pega", "pegou", "botar", "coloca", "colocar",
        };
        QSet<QString> s;
        for (const char *w : list) {
            s.insert(QString::fromUtf8(w));
        }
        return s;
    }();
    return words;
}

struct Token {
    int start = 0;
    int end = 0; ///< exclusive
};

/// Letters, digits and the marks that live inside a word ("G-Tran",
/// "d'água"). A hyphen and an apostrophe only count in the middle.
bool isWordChar(QChar c) { return c.isLetterOrNumber(); }

QList<Token> tokenize(const QString &text)
{
    QList<Token> tokens;
    int i = 0;
    const int n = int(text.size());
    while (i < n) {
        if (!isWordChar(text[i])) {
            ++i;
            continue;
        }
        Token t;
        t.start = i;
        while (i < n) {
            if (isWordChar(text[i])) {
                ++i;
            } else if ((text[i] == QLatin1Char('-') || text[i] == QLatin1Char('\'')) && i + 1 < n
                       && isWordChar(text[i + 1])) {
                i += 2;
            } else {
                break;
            }
        }
        t.end = i;
        tokens.append(t);
    }
    return tokens;
}

/// Only whitespace between two words: the span may cross it. Any punctuation
/// breaks it (F.9, item 3).
bool onlySpaceBetween(const QString &text, const Token &a, const Token &b)
{
    for (int i = a.end; i < b.start; ++i) {
        if (!text[i].isSpace()) {
            return false;
        }
    }
    return true;
}

} // namespace

CustomWords::CustomWords(const QString &list, double threshold) : m_threshold(threshold)
{
    const QStringList lines = list.split(QLatin1Char('\n'));
    QSet<QString> seen;
    for (QString line : lines) {
        line = line.simplified();
        // A comma also separates: the old Vocabulary field was comma-separated.
        for (QString form : line.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            form = form.trimmed();
            const QString key = comparisonKey(form);
            if (key.isEmpty() || seen.contains(form)) {
                continue;
            }
            seen.insert(form);
            m_entries.append({form, key, phoneticKey(form)});
        }
    }
}

QStringList CustomWords::terms() const
{
    QStringList out;
    for (const Entry &e : m_entries) {
        out << e.form;
    }
    return out;
}

QString CustomWords::comparisonKey(const QString &text)
{
    const QString nfd = text.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(nfd.size());
    for (const QChar c : nfd) {
        if (c.category() == QChar::Mark_NonSpacing) {
            continue;
        }
        if (c.isLetterOrNumber()) {
            out.append(c.toLower());
        }
    }
    return out;
}

QString CustomWords::phoneticKey(const QString &text)
{
    // The ç goes before the accents are stripped, otherwise it becomes c and then k.
    QString s = text.toLower();
    s.replace(QChar(0x00E7), QLatin1Char('s'));
    s = comparisonKey(s);

    static const QList<QPair<QRegularExpression, QString>> rules = [] {
        auto re = [](const char *p) { return QRegularExpression(QString::fromLatin1(p)); };
        return QList<QPair<QRegularExpression, QString>>{
            {re("ch|sh"), QStringLiteral("x")},
            {re("lh"), QStringLiteral("l")},
            {re("nh"), QStringLiteral("n")},
            {re("ph"), QStringLiteral("f")},
            {re("qu(?=[ei])"), QStringLiteral("k")},
            {re("gu(?=[ei])"), QStringLiteral("g")},
            {re("c(?=[ei])"), QStringLiteral("s")},
            {re("s[sc](?=[ei])"), QStringLiteral("s")},
            {re("ss"), QStringLiteral("s")},
            {re("(?<=[aeiou])s(?=[aeiou])"), QStringLiteral("z")},
            {re("g(?=[ei])"), QStringLiteral("j")},
            {re("[cqk]"), QStringLiteral("k")},
            {re("w"), QStringLiteral("v")},
            {re("y"), QStringLiteral("i")},
            {re("h"), QString()},
            {re("m(?=[^aeiou]|$)"), QStringLiteral("n")},
            {re("l(?=[^aeiou]|$)"), QStringLiteral("u")},
            {re("e$"), QStringLiteral("i")},
            {re("o$"), QStringLiteral("u")},
            {re("(.)\\1+"), QStringLiteral("\\1")},
        };
    }();
    for (const auto &[pattern, replacement] : rules) {
        s.replace(pattern, replacement);
    }
    return s;
}

int CustomWords::editDistance(const QString &a, const QString &b)
{
    const int n = int(a.size()), m = int(b.size());
    QList<QList<int>> d(n + 1, QList<int>(m + 1, 0));
    for (int i = 0; i <= n; ++i) {
        d[i][0] = i;
    }
    for (int j = 0; j <= m; ++j) {
        d[0][j] = j;
    }
    for (int i = 1; i <= n; ++i) {
        for (int j = 1; j <= m; ++j) {
            const int cost = a[i - 1] == b[j - 1] ? 0 : 1;
            d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) {
                d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
            }
        }
    }
    return d[n][m];
}

double CustomWords::score(const QString &candidate, const QString &target)
{
    const QString a = comparisonKey(candidate), b = comparisonKey(target);
    const int longest = int(std::max(a.size(), b.size()));
    if (longest == 0) {
        return 1.0;
    }
    double s = double(editDistance(a, b)) / longest;
    if (phoneticKey(candidate) == phoneticKey(target)) {
        s *= 0.3;
    }
    return s;
}

bool CustomWords::isCommonWord(const QString &word)
{
    return commonWords().contains(word.toLower()) || commonWords().contains(comparisonKey(word));
}

QString CustomWords::apply(const QString &text) const
{
    if (m_entries.isEmpty() || text.isEmpty()) {
        return text;
    }
    const QList<Token> tokens = tokenize(text);

    struct Match {
        int startToken;
        int count;
        double score;
        const Entry *entry;
    };
    QList<Match> matches;
    for (int i = 0; i < tokens.size(); ++i) {
        for (int n = 1; n <= 3 && i + n <= tokens.size(); ++n) {
            if (n > 1 && !onlySpaceBetween(text, tokens[i + n - 2], tokens[i + n - 1])) {
                break;
            }
            const QString span = text.mid(tokens[i].start, tokens[i + n - 1].end - tokens[i].start);
            const QString key = comparisonKey(span);
            if (key.isEmpty() || std::all_of(key.cbegin(), key.cend(), [](QChar c) { return c.isDigit(); })) {
                continue;
            }
            if (n == 1 && isCommonWord(span)) {
                continue;
            }
            // A multi-word span never swallows a common word: without this,
            // "DETRAN e" became "DETRAN" (measured on the fixed set).
            if (n > 1) {
                bool hasCommon = false;
                for (int k = i; k < i + n && !hasCommon; ++k) {
                    hasCommon = isCommonWord(text.mid(tokens[k].start, tokens[k].end - tokens[k].start));
                }
                if (hasCommon) {
                    continue;
                }
            }
            // It already is, exactly, one of the registered forms: leave it
            // alone, otherwise "GETRAN" could become "DETRAN", one letter away.
            if (std::any_of(m_entries.cbegin(), m_entries.cend(), [&](const Entry &e) { return e.form == span; })) {
                continue;
            }
            const QString phon = phoneticKey(span);
            for (const Entry &e : m_entries) {
                if (span == e.form) {
                    continue; // already as registered: leave it alone
                }
                double s;
                if (key == e.key) {
                    s = 0.0; // only case or accents differ: "itau" → "Itaú"
                } else if (e.key.size() < 4 || key.size() < 4) {
                    continue; // too short to compare approximately
                } else {
                    const int longest = int(std::max(key.size(), e.key.size()));
                    if (double(std::abs(int(key.size()) - int(e.key.size()))) / longest > 0.25) {
                        continue;
                    }
                    s = double(editDistance(key, e.key)) / longest;
                    if (phon == e.phonetic) {
                        s *= 0.3;
                    }
                }
                if (s < m_threshold) {
                    matches.append({i, n, s, &e});
                }
            }
        }
    }
    if (matches.isEmpty()) {
        return text;
    }
    // The lowest score wins; on a tie, the longest span. Spans that overlap
    // are not replaced twice.
    std::sort(matches.begin(), matches.end(), [](const Match &a, const Match &b) {
        if (a.score != b.score) {
            return a.score < b.score;
        }
        return a.count > b.count;
    });
    QList<bool> used(tokens.size(), false);
    QList<Match> chosen;
    for (const Match &m : std::as_const(matches)) {
        bool free = true;
        for (int k = m.startToken; k < m.startToken + m.count; ++k) {
            free = free && !used[k];
        }
        if (!free) {
            continue;
        }
        for (int k = m.startToken; k < m.startToken + m.count; ++k) {
            used[k] = true;
        }
        chosen.append(m);
    }
    std::sort(chosen.begin(), chosen.end(), [](const Match &a, const Match &b) { return a.startToken > b.startToken; });
    QString out = text;
    for (const Match &m : std::as_const(chosen)) {
        const int from = tokens[m.startToken].start;
        const int to = tokens[m.startToken + m.count - 1].end;
        out.replace(from, to - from, m.entry->form);
    }
    return out;
}

} // namespace surr
