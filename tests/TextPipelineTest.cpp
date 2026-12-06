#include "CustomWords.h"
#include "TextPipeline.h"
#include "TextReplacer.h"
#include "UserHook.h"

#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace surr;

/**
 * Text stages: the fixed order, the fillers, the guards, the hook and the
 * fixed evaluation set for custom words (F7.2): cases that must change and
 * cases that must NOT change. Goal: zero false positives and 90% or more
 * hits.
 */
class TextPipelineTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void comparisonAndPhoneticKeys();
    void customWordsEvaluationSet();
    void emptyListChangesNothing();
    void doesNotCrossPunctuationAndKeepsIt();
    void orderIsGuardsFillersWordsReplacements();
    void replacementsRunAgainAfterPostProcess();
    void customWordsRunAgainAfterPostProcess();
    void fixedTermsJoinVocabularyAndCustomWords();
    void correctionsAreTheRulesThatApply();
    void fillersRemovedOnlyNonWords();
    void fillersCollapseTripleRepeats();
    void vocabularyEchoIsNoSpeech();
    void phantomPhraseOnlyWithLittleSpeech();
    void hookWorksFailsAndTimesOut();
    void trailingSpaceOnlyWhenAsked();

private:
    static QString words()
    {
        return QStringLiteral("GETRAN\nDETRAN\nItaú\nKubernetes\nPostgreSQL\nCepify\nDaniel Freitas\nKWallet\n"
                              "Wayland\nParakeet\nJoão Pedro\nBradesco\nFortaleza\nvistoriaws\npgharbor\n"
                              "Groq\nSurr\nCeará\nQwen\nPipeWire\nOllama\nAnthropic\nOpenRouter\nNubank");
    }
};

void TextPipelineTest::comparisonAndPhoneticKeys()
{
    QCOMPARE(CustomWords::comparisonKey(QStringLiteral("Itaú")), QStringLiteral("itau"));
    QCOMPARE(CustomWords::comparisonKey(QStringLiteral("G-Tran")), QStringLiteral("gtran"));
    QCOMPARE(CustomWords::phoneticKey(QStringLiteral("cebola")), CustomWords::phoneticKey(QStringLiteral("sebola")));
    QCOMPARE(CustomWords::phoneticKey(QStringLiteral("chave")), CustomWords::phoneticKey(QStringLiteral("xave")));
    QCOMPARE(CustomWords::phoneticKey(QStringLiteral("casa")), CustomWords::phoneticKey(QStringLiteral("kaza")));
    QCOMPARE(CustomWords::phoneticKey(QStringLiteral("Kubernetes")), CustomWords::phoneticKey(QStringLiteral("cubernetes")));
    QCOMPARE(CustomWords::editDistance(QStringLiteral("abcd"), QStringLiteral("abdc")), 1); // transposition
}

void TextPipelineTest::customWordsEvaluationSet()
{
    // {input, expected}. Expected equal to the input = must NOT change.
    const QList<QPair<QString, QString>> cases{
        // --- must change ---
        {QStringLiteral("o g-tran caiu de novo"), QStringLiteral("o GETRAN caiu de novo")},
        {QStringLiteral("abri um chamado no gtran"), QStringLiteral("abri um chamado no GETRAN")},
        {QStringLiteral("o G Tran está fora"), QStringLiteral("o GETRAN está fora")},
        {QStringLiteral("Getran"), QStringLiteral("GETRAN")},
        {QStringLiteral("o getram travou"), QStringLiteral("o GETRAN travou")},
        {QStringLiteral("liga pro detran"), QStringLiteral("liga pro DETRAN")},
        {QStringLiteral("paguei no itau"), QStringLiteral("paguei no Itaú")},
        {QStringLiteral("conta do ITAU"), QStringLiteral("conta do Itaú")},
        {QStringLiteral("subi no cubernetes"), QStringLiteral("subi no Kubernetes")},
        {QStringLiteral("o kubernetis reiniciou"), QStringLiteral("o Kubernetes reiniciou")},
        {QStringLiteral("cluster de kubernets"), QStringLiteral("cluster de Kubernetes")},
        {QStringLiteral("banco postgres QL"), QStringLiteral("banco PostgreSQL")},
        {QStringLiteral("migrei o post gree sql"), QStringLiteral("migrei o PostgreSQL")},
        {QStringLiteral("o postgresql caiu"), QStringLiteral("o PostgreSQL caiu")},
        {QStringLiteral("o servidor da sepify"), QStringLiteral("o servidor da Cepify")},
        {QStringLiteral("cepifai respondeu"), QStringLiteral("Cepify respondeu")},
        {QStringLiteral("fala com o daniel freitas"), QStringLiteral("fala com o Daniel Freitas")},
        {QStringLiteral("Daniel Freita mandou"), QStringLiteral("Daniel Freitas mandou")},
        {QStringLiteral("a senha está no kwallet"), QStringLiteral("a senha está no KWallet")},
        {QStringLiteral("abre o k wallet"), QStringLiteral("abre o KWallet")},
        {QStringLiteral("no wayland não funciona"), QStringLiteral("no Wayland não funciona")},
        {QStringLiteral("no weyland"), QStringLiteral("no Wayland")},
        {QStringLiteral("o modelo parakit"), QStringLiteral("o modelo Parakeet")},
        {QStringLiteral("baixei o parakeet"), QStringLiteral("baixei o Parakeet")},
        {QStringLiteral("o joão pedro ligou"), QStringLiteral("o João Pedro ligou")},
        {QStringLiteral("o joao pedro ligou"), QStringLiteral("o João Pedro ligou")},
        {QStringLiteral("cartão do bradesco"), QStringLiteral("cartão do Bradesco")},
        {QStringLiteral("cartão do bradescu"), QStringLiteral("cartão do Bradesco")},
        {QStringLiteral("cheguei em fortaleza"), QStringLiteral("cheguei em Fortaleza")},
        {QStringLiteral("o vistoria ws parou"), QStringLiteral("o vistoriaws parou")},
        {QStringLiteral("o vistoria WS"), QStringLiteral("o vistoriaws")},
        {QStringLiteral("use o pg harbor"), QStringLiteral("use o pgharbor")},
        {QStringLiteral("a groq respondeu"), QStringLiteral("a Groq respondeu")},
        {QStringLiteral("estado do ceara"), QStringLiteral("estado do Ceará")},
        {QStringLiteral("o pipe wire travou"), QStringLiteral("o PipeWire travou")},
        {QStringLiteral("o pipewire travou"), QStringLiteral("o PipeWire travou")},
        {QStringLiteral("rodei no olama"), QStringLiteral("rodei no Ollama")},
        {QStringLiteral("a antropic lançou"), QStringLiteral("a Anthropic lançou")},
        {QStringLiteral("pela open router"), QStringLiteral("pela OpenRouter")},
        {QStringLiteral("pela openrouter"), QStringLiteral("pela OpenRouter")},
        {QStringLiteral("cartão nu bank"), QStringLiteral("cartão Nubank")},
        {QStringLiteral("GETRAN, DETRAN e Itaú."), QStringLiteral("GETRAN, DETRAN e Itaú.")}, // already right
        // --- must NOT change (false positive) ---
        {QStringLiteral("vou para casa"), QStringLiteral("vou para casa")},
        {QStringLiteral("como foi o dia"), QStringLiteral("como foi o dia")},
        {QStringLiteral("o detalhe da tela"), QStringLiteral("o detalhe da tela")},
        {QStringLiteral("a tranca da porta"), QStringLiteral("a tranca da porta")},
        {QStringLiteral("o trem atrasou"), QStringLiteral("o trem atrasou")},
        {QStringLiteral("fortalecer a equipe"), QStringLiteral("fortalecer a equipe")},
        {QStringLiteral("ganhei um bracelete"), QStringLiteral("ganhei um bracelete")},
        {QStringLiteral("a vistoria do carro"), QStringLiteral("a vistoria do carro")},
        {QStringLiteral("o ceará e o pará"), QStringLiteral("o Ceará e o pará")},
        {QStringLiteral("passei pela ponte"), QStringLiteral("passei pela ponte")},
        {QStringLiteral("o grupo se reuniu"), QStringLiteral("o grupo se reuniu")},
        {QStringLiteral("o João chegou"), QStringLiteral("o João chegou")},
        {QStringLiteral("o Pedro saiu"), QStringLiteral("o Pedro saiu")},
        {QStringLiteral("a carteira sumiu"), QStringLiteral("a carteira sumiu")},
        {QStringLiteral("um paraquedas"), QStringLiteral("um paraquedas")},
        {QStringLiteral("o surfista"), QStringLiteral("o surfista")},
        {QStringLiteral("a orquestra tocou"), QStringLiteral("a orquestra tocou")},
        {QStringLiteral("abriu o banco"), QStringLiteral("abriu o banco")},
        {QStringLiteral("o postal chegou"), QStringLiteral("o postal chegou")},
        {QStringLiteral("o surto passou"), QStringLiteral("o surto passou")},
        {QStringLiteral("dez reais"), QStringLiteral("dez reais")},
        {QStringLiteral("uma antena nova"), QStringLiteral("uma antena nova")},
        {QStringLiteral("o tran do sistema"), QStringLiteral("o tran do sistema")},
        {QStringLiteral("o 2026 chegou"), QStringLiteral("o 2026 chegou")},
        {QStringLiteral("quero"), QStringLiteral("quero")},
    };
    int hits = 0, shouldChange = 0, falsePositives = 0;
    QStringList report;
    const CustomWords cw(words(), 0.18);
    for (const auto &[in, expected] : cases) {
        const QString got = cw.apply(in);
        if (in == expected) {
            if (got != in) {
                ++falsePositives;
                report << QStringLiteral("FALSE POSITIVE: \"%1\" → \"%2\"").arg(in, got);
            }
            continue;
        }
        ++shouldChange;
        if (got == expected) {
            ++hits;
        } else {
            report << QStringLiteral("missed: \"%1\" → \"%2\" (expected \"%3\")").arg(in, got, expected);
        }
    }
    const int falseCases = int(std::count_if(cases.cbegin(), cases.cend(), [](const auto &c) { return c.first == c.second; }));
    qInfo().noquote() << QStringLiteral("custom words: %1 cases (%2 to change, %3 that must not change); hits %4/%2 (%5%); false positives %6")
                             .arg(cases.size()).arg(shouldChange).arg(falseCases).arg(hits)
                             .arg(QString::number(100.0 * hits / shouldChange, 'f', 1)).arg(falsePositives);
    for (const QString &r : std::as_const(report)) {
        qInfo().noquote() << "  " << r;
    }
    QVERIFY(cases.size() >= 60);
    QVERIFY(falseCases >= 20);
    QCOMPARE(falsePositives, 0);
    QVERIFY2(hits * 10 >= shouldChange * 9, "hit rate below 90%");
}

void TextPipelineTest::emptyListChangesNothing()
{
    const CustomWords none;
    QVERIFY(none.isEmpty());
    QCOMPARE(none.apply(QStringLiteral("o gtran caiu")), QStringLiteral("o gtran caiu"));
}

void TextPipelineTest::doesNotCrossPunctuationAndKeepsIt()
{
    const CustomWords cw(QStringLiteral("Daniel Freitas"));
    // The comma separates: "daniel, freitas" is not a single span.
    QCOMPARE(cw.apply(QStringLiteral("daniel, freitas")), QStringLiteral("daniel, freitas"));
    const CustomWords g(QStringLiteral("GETRAN"));
    QCOMPARE(g.apply(QStringLiteral("(gtran).")), QStringLiteral("(GETRAN)."));
}

void TextPipelineTest::orderIsGuardsFillersWordsReplacements()
{
    TextContext c;
    c.customWords = QStringLiteral("GETRAN");
    c.removeFillers = true;
    // The exact replacement runs last: it beats the custom word.
    c.replacements = QStringLiteral("GETRAN = Getran (sistema)");
    const TextOutcome o = TextPipeline::process(QStringLiteral("hã, o gtran caiu"), c);
    QVERIFY(!o.noSpeech);
    QCOMPARE(o.text, QStringLiteral("o Getran (sistema) caiu"));
}

void TextPipelineTest::replacementsRunAgainAfterPostProcess()
{
    TextContext c;
    c.replacements = QStringLiteral("G-Tran = GETRAN");
    QCOMPARE(TextPipeline::afterPostProcess(QStringLiteral("O G-Tran caiu."), c), QStringLiteral("O GETRAN caiu."));
}

void TextPipelineTest::customWordsRunAgainAfterPostProcess()
{
    // The LLM may rewrite a term in a way that no replacement foresees; the
    // custom word catches it on the way back.
    TextContext c;
    c.customWords = QStringLiteral("Teodósio");
    c.customWordsThreshold = 0.18;
    QCOMPARE(TextPipeline::afterPostProcess(QStringLiteral("Fala com o Teodózio amanhã."), c),
             QStringLiteral("Fala com o Teodósio amanhã."));
    // A common word stays untouched.
    QCOMPARE(TextPipeline::afterPostProcess(QStringLiteral("A renda subiu."), c), QStringLiteral("A renda subiu."));
}

void TextPipelineTest::fixedTermsJoinVocabularyAndCustomWords()
{
    QCOMPARE(TextPipeline::fixedTerms(QStringLiteral("GETRAN, SNA , merge request"),
                                      QStringLiteral("Detran-CE\n\ngetran\nTeodósio")),
             (QStringList{QStringLiteral("GETRAN"), QStringLiteral("SNA"), QStringLiteral("merge request"),
                          QStringLiteral("Detran-CE"), QStringLiteral("Teodósio")}));
    QVERIFY(TextPipeline::fixedTerms(QString(), QString()).isEmpty());
}

void TextPipelineTest::correctionsAreTheRulesThatApply()
{
    // The same reader as the TextReplacer: what goes to the LLM is what applies.
    const auto c = TextReplacer::corrections(QStringLiteral(
        " G-Tran , GTRAN = GETRAN \nno equals sign\n= empty on the left\nsomething =\nCloud Code = Claude Code"));
    QCOMPARE(c.size(), 2);
    QCOMPARE(c.at(0).variants, (QStringList{QStringLiteral("G-Tran"), QStringLiteral("GTRAN")}));
    QCOMPARE(c.at(0).replacement, QStringLiteral("GETRAN"));
    QCOMPARE(c.at(1).variants, QStringList{QStringLiteral("Cloud Code")});
    QCOMPARE(c.at(1).replacement, QStringLiteral("Claude Code"));
    // And the TextReplacer applies exactly those.
    QCOMPARE(TextReplacer(QStringLiteral("no equals sign\nCloud Code = Claude Code")).apply(QStringLiteral("abre o cloud code")),
             QStringLiteral("abre o Claude Code"));
}

void TextPipelineTest::fillersRemovedOnlyNonWords()
{
    QCOMPARE(TextPipeline::removeFillers(QStringLiteral("hã, eu acho que ahn vai dar certo")),
             QStringLiteral("eu acho que vai dar certo"));
    QCOMPARE(TextPipeline::removeFillers(QStringLiteral("hum, então tá")), QStringLiteral("então tá"));
    QCOMPARE(TextPipeline::removeFillers(QStringLiteral("éé, vamos lá")), QStringLiteral("vamos lá"));
    // Preservation: real words stay.
    for (const char *keep : {"é isso, né", "então é verdade", "ah, entendi", "há três dias", "um dois três",
                             "humano", "hambúrguer", "mmorpg"}) {
        QCOMPARE(TextPipeline::removeFillers(QString::fromUtf8(keep)), QString::fromUtf8(keep));
    }
}

void TextPipelineTest::fillersCollapseTripleRepeats()
{
    QCOMPARE(TextPipeline::removeFillers(QStringLiteral("que que que eu fiz")), QStringLiteral("que eu fiz"));
    // Two repetitions may be on purpose ("muito muito bom"): they stay.
    QCOMPARE(TextPipeline::removeFillers(QStringLiteral("muito muito bom")), QStringLiteral("muito muito bom"));
}

void TextPipelineTest::vocabularyEchoIsNoSpeech()
{
    TextContext c;
    c.vocabulary = QStringLiteral("GETRAN, DETRAN, Itaú, Kubernetes");
    QVERIFY(TextPipeline::process(QStringLiteral("GETRAN, DETRAN, Itaú, Kubernetes."), c).noSpeech);
    // Real speech that mentions two terms is not an echo.
    QVERIFY(!TextPipeline::process(QStringLiteral("o GETRAN e o DETRAN estão fora do ar hoje"), c).noSpeech);
}

void TextPipelineTest::phantomPhraseOnlyWithLittleSpeech()
{
    TextContext little;
    little.speechMs = 300;
    QVERIFY(TextPipeline::process(QStringLiteral("Legendas pela comunidade Amara.org"), little).noSpeech);
    QVERIFY(TextPipeline::process(QStringLiteral("Obrigado por assistir!"), little).noSpeech);
    QVERIFY(TextPipeline::process(QStringLiteral("[Música]"), little).noSpeech);
    QVERIFY(TextPipeline::process(QStringLiteral("♪ ♪"), little).noSpeech);
    TextContext vadOff; // speechMs = −1: VAD off counts too
    QVERIFY(TextPipeline::process(QStringLiteral("Tchau, tchau."), vadOff).noSpeech);
    TextContext lots;
    lots.speechMs = 4000; // really spoke: "obrigado por assistir" stays
    QVERIFY(!TextPipeline::process(QStringLiteral("Obrigado por assistir"), lots).noSpeech);
    QVERIFY(!TextPipeline::process(QStringLiteral("Tchau, até amanhã"), little).noSpeech);
}

void TextPipelineTest::hookWorksFailsAndTimesOut()
{
    QTemporaryDir dir;
    auto script = [&](const char *name, const QByteArray &body) {
        const QString p = dir.filePath(QString::fromLatin1(name));
        QFile f(p);
        [[maybe_unused]] const bool ok = f.open(QIODevice::WriteOnly);
        f.write("#!/bin/sh\n" + body);
        f.close();
        QFile::setPermissions(p, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return p;
    };
    UserHook hook;
    hook.setTimeoutMs(1500);
    auto runHook = [&](const QString &prog, const QString &in) {
        QString result;
        bool ok = false, done = false;
        hook.run(prog, in, [&](const QString &r, bool o, const QString &) { result = r; ok = o; done = true; });
        [[maybe_unused]] const bool finished = QTest::qWaitFor([&] { return done; }, 5000);
        return qMakePair(result, ok);
    };
    // Works: returns it in uppercase. The text is data, never a command.
    const auto upper = runHook(script("uppercase", "tr '[:lower:]' '[:upper:]'\n"), QStringLiteral("oi; rm -rf ~"));
    QVERIFY(upper.second);
    QCOMPARE(upper.first, QStringLiteral("OI; RM -RF ~"));
    // Fails: a non-zero code returns the original.
    const auto fails = runHook(script("fails", "exit 3\n"), QStringLiteral("original"));
    QVERIFY(!fails.second);
    QCOMPARE(fails.first, QStringLiteral("original"));
    // Hangs: the deadline expires and the original is returned.
    QElapsedTimer t;
    t.start();
    const auto hangs = runHook(script("hangs", "sleep 30\n"), QStringLiteral("original"));
    QVERIFY(!hangs.second);
    QCOMPARE(hangs.first, QStringLiteral("original"));
    QVERIFY(t.elapsed() < 4000);
    // Missing: returns the original.
    QCOMPARE(runHook(dir.filePath(QStringLiteral("does-not-exist")), QStringLiteral("x")).first, QStringLiteral("x"));
}

void TextPipelineTest::trailingSpaceOnlyWhenAsked()
{
    using TextPipeline::withTrailingSpace;
    // Off (the default): nothing changes.
    QCOMPARE(withTrailingSpace(QStringLiteral("Olá."), false), QStringLiteral("Olá."));
    // On: one space, only once.
    QCOMPARE(withTrailingSpace(QStringLiteral("Olá."), true), QStringLiteral("Olá. "));
    QCOMPARE(withTrailingSpace(QStringLiteral("Olá. "), true), QStringLiteral("Olá. "));
    // A line break at the end already separates; empty stays empty.
    QCOMPARE(withTrailingSpace(QStringLiteral("Lista:\n"), true), QStringLiteral("Lista:\n"));
    QCOMPARE(withTrailingSpace(QString(), true), QString());
}

QTEST_GUILESS_MAIN(TextPipelineTest)
#include "TextPipelineTest.moc"
