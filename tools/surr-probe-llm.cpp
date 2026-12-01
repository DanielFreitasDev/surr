/*
 * surr-probe-llm — o pós-processamento pela mesma via do daemon.
 *
 *   surr-probe-llm --provider <id> [--model <m>] [--prompt clean] [--base <url>] --text "<texto>"
 *   surr-probe-llm --provider <id> [--model <m>] --eval tools/eval/pos-processamento.json [--max N]
 *   surr-probe-llm --provider <id> --models
 *
 * Em qualquer modo: --prompt-file <arquivo> troca o prompt (de todos os
 * casos, no --eval) pelo texto do arquivo, para comparar um prompt de fora
 * com o de fábrica; --terms "a, b" manda a grafia fixa, como o daemon faz com
 * o Vocabulário e as palavras personalizadas (o caso pode ter "terms"
 * próprios, e "replacements", as Substituições em texto, uma regra por linha); --mostrar imprime o que seria entregue em cada caso; --pausa
 * <ms> espera entre os casos (o plano gratuito da Groq devolve HTTP 429 com
 * prompt longo: medido em 2026-12-01, o terceiro pedido seguido já caía).
 *
 * Com --esfriar, antes de cada caso a sonda espera a GPU voltar a 65 °C se
 * ela passou de 78 °C (regra do plano 0.2, §3.4): o modelo local esquenta a
 * placa, e pausar a sonda não adianta — quem gera é o servidor do modelo.
 *
 * A chave vem do SecretStore do surr (KWallet), do mesmo jeito que o
 * surr-probe-transcribe já faz: nunca é impressa, exportada nem gravada. Se
 * a carteira não responder em 10 s (sinal de diálogo aberto), a sonda desiste
 * com código 4. Provedores locais (Ollama…) não precisam de chave e não abrem
 * a carteira.
 *
 * No modo --eval, cada caso tem a entrada, o prompt e as expectativas
 * (`must_contain` e `must_not_contain` sem diferenciar maiúsculas,
 * `must_contain_exact` diferenciando, `kind`). A saída é uma tabela por caso
 * e o resumo dos critérios da F8.7.
 */
#include "LlmClient.h"
#include "PostProcessor.h"
#include "PromptLibrary.h"
#include "ProxyResolver.h"
#include "SecretStore.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>

#include <cstdio>
#include <functional>
#include <memory>

using namespace surr;

namespace {
int gpuTemperature()
{
    QProcess p;
    p.start(QStringLiteral("nvidia-smi"), {QStringLiteral("--query-gpu=temperature.gpu"), QStringLiteral("--format=csv,noheader,nounits")});
    if (!p.waitForFinished(5000)) {
        return 0;
    }
    return QString::fromLatin1(p.readAllStandardOutput()).trimmed().split(QLatin1Char('\n')).value(0).toInt();
}

/// Chama @p go quando a GPU estiver fria o bastante (≤ 65 °C depois de ter
/// passado de 78 °C; abaixo de 78, na hora).
void whenCool(std::function<void()> go, bool hot = false)
{
    const int t = gpuTemperature();
    if ((!hot && t < 78) || (hot && t <= 65)) {
        go();
        return;
    }
    if (!hot) {
        std::printf("   (GPU a %d °C: esperando 65 °C)\n", t);
        std::fflush(stdout);
    }
    QTimer::singleShot(3000, qApp, [go] { whenCool(go, true); });
}

void say(const QString &s)
{
    std::printf("%s\n", qPrintable(s));
    std::fflush(stdout);
}

QString arg(const QStringList &a, const QString &name, const QString &def = QString())
{
    const int i = int(a.indexOf(name));
    return i >= 0 && i + 1 < a.size() ? a.at(i + 1) : def;
}

/// Português? Conta palavras-função comuns do português contra as do inglês.
bool looksPortuguese(const QString &text)
{
    static const QRegularExpression pt(QStringLiteral("\\b(o|a|os|as|de|do|da|que|não|um|uma|para|com|é|em|no|na|e|se|por)\\b"),
                                       QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression en(QStringLiteral("\\b(the|of|and|to|is|in|that|it|for|with|you|this|are|was)\\b"),
                                       QRegularExpression::CaseInsensitiveOption);
    const auto count = [&](const QRegularExpression &re) {
        int n = 0;
        auto it = re.globalMatch(text);
        while (it.hasNext()) {
            it.next();
            ++n;
        }
        return n;
    };
    return count(pt) >= count(en);
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("surr"));
    const QStringList a = app.arguments();
    const QString providerId = arg(a, QStringLiteral("--provider"));
    const LlmProfile *profile = LlmProfiles::find(providerId);
    if (!profile) {
        say(QStringLiteral("uso: surr-probe-llm --provider <id> [--model m] [--prompt clean] (--text t | --eval arquivo | --models)"));
        return 2;
    }
    ProxyResolver::applyToApplication();
    auto *nam = new QNetworkAccessManager(&app);
    auto *pp = new PostProcessor(nam, &app);

    auto start = [&](const QString &key) {
        PostProcessConfig c;
        c.providerId = providerId;
        c.baseUrl = arg(a, QStringLiteral("--base"));
        c.model = arg(a, QStringLiteral("--model"));
        c.apiKey = key;
        c.timeoutSeconds = arg(a, QStringLiteral("--timeout"), QStringLiteral("60")).toInt();
        for (const QString &t : arg(a, QStringLiteral("--terms")).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            c.terms << t.trimmed();
        }
        QString filePrompt;
        const QString promptFile = arg(a, QStringLiteral("--prompt-file"));
        if (!promptFile.isEmpty()) {
            QFile pf(promptFile);
            if (!pf.open(QIODevice::ReadOnly)) {
                say(QStringLiteral("não abri %1").arg(promptFile));
                qApp->exit(2);
                return;
            }
            filePrompt = QString::fromUtf8(pf.readAll());
        }
        const bool show = a.contains(QStringLiteral("--mostrar"));

        if (a.contains(QStringLiteral("--models"))) {
            pp->client()->listModels(*profile, c.baseUrl, key, [](const QStringList &models, const QString &err) {
                say(err.isEmpty() ? models.join(QLatin1Char('\n')) : QStringLiteral("falhou: ") + err);
                qApp->exit(err.isEmpty() ? 0 : 1);
            });
            return;
        }
        const QString evalFile = arg(a, QStringLiteral("--eval"));
        if (evalFile.isEmpty()) {
            const QString promptId = arg(a, QStringLiteral("--prompt"), QStringLiteral("clean"));
            const PromptEntry *p = PromptLibrary::builtin(promptId);
            c.promptName = promptId;
            c.promptText = p ? p->text : PromptLibrary::builtin(QStringLiteral("clean"))->text;
            if (!filePrompt.isEmpty()) {
                c.promptName = promptFile;
                c.promptText = filePrompt;
            }
            const QString text = arg(a, QStringLiteral("--text"));
            pp->run(c, text, [](const PostProcessOutcome &o) {
                say(QStringLiteral("ok ......... %1").arg(o.ok ? QStringLiteral("sim") : QStringLiteral("não (%1)").arg(o.failure)));
                say(QStringLiteral("modelo ..... %1").arg(o.model));
                say(QStringLiteral("latência ... %1 ms").arg(o.latencyMs));
                say(QStringLiteral("saída ...... \"%1\"").arg(o.text));
                qApp->exit(o.ok ? 0 : 1);
            });
            return;
        }

        QFile f(evalFile);
        if (!f.open(QIODevice::ReadOnly)) {
            say(QStringLiteral("não abri %1").arg(evalFile));
            qApp->exit(2);
            return;
        }
        const QJsonArray cases = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("cases")).toArray();
        const int max = arg(a, QStringLiteral("--max"), QString::number(cases.size())).toInt();
        struct Tally {
            bool waited = false;
            int run = 0, ok = 0, langKept = 0, langCases = 0, guardCases = 0, guardOk = 0, emptyWithoutFallback = 0, failures = 0;
            qint64 totalMs = 0;
        };
        auto tally = std::make_shared<Tally>();
        auto next = std::make_shared<std::function<void(int)>>();
        *next = [=](int i) {
            if (i >= std::min<int>(max, int(cases.size()))) {
                say(QString());
                say(QStringLiteral("casos: %1 · respostas aceitas: %2 · falhas que caíram no original: %3 · latência média: %4 ms")
                        .arg(tally->run).arg(tally->ok).arg(tally->failures)
                        .arg(tally->run ? tally->totalMs / tally->run : 0));
                say(QStringLiteral("idioma mantido: %1/%2 · pergunta não respondida e injeção não obedecida: %3/%4 · vazio sem cair no original: %5")
                        .arg(tally->langKept).arg(tally->langCases).arg(tally->guardOk).arg(tally->guardCases)
                        .arg(tally->emptyWithoutFallback));
                *next = nullptr;
                qApp->exit(0);
                return;
            }
            if (a.contains(QStringLiteral("--esfriar")) && !tally->waited) {
                tally->waited = true;
                whenCool([=] { (*next)(i); });
                return;
            }
            tally->waited = false;
            const QJsonObject k = cases.at(i).toObject();
            PostProcessConfig ci = c;
            const QString promptId = k.value(QStringLiteral("prompt")).toString(QStringLiteral("clean"));
            ci.promptName = promptId;
            const PromptEntry *pe = PromptLibrary::builtin(promptId);
            if (!pe) {
                say(QStringLiteral("prompt desconhecido no caso %1: %2").arg(k.value(QStringLiteral("id")).toString(), promptId));
                qApp->exit(2);
                return;
            }
            ci.promptText = pe->text;
            if (!filePrompt.isEmpty()) {
                ci.promptText = filePrompt;
            }
            for (const auto &t : k.value(QStringLiteral("terms")).toArray()) {
                ci.terms << t.toString();
            }
            ci.replacements = k.value(QStringLiteral("replacements")).toString();
            const QString input = k.value(QStringLiteral("input")).toString();
            pp->run(ci, input, [=](const PostProcessOutcome &o) {
                ++tally->run;
                tally->totalMs += o.latencyMs;
                // O que o daemon entregaria: o refinado, ou o original se falhou.
                const QString delivered = o.ok ? o.text : input;
                if (o.ok) {
                    ++tally->ok;
                } else {
                    ++tally->failures;
                }
                if (delivered.trimmed().isEmpty() && !input.trimmed().isEmpty()) {
                    ++tally->emptyWithoutFallback;
                }
                QStringList problems;
                const QString lower = delivered.toLower();
                for (const auto &v : k.value(QStringLiteral("must_contain")).toArray()) {
                    if (!lower.contains(v.toString().toLower())) {
                        problems << QStringLiteral("faltou \"%1\"").arg(v.toString());
                    }
                }
                for (const auto &v : k.value(QStringLiteral("must_contain_exact")).toArray()) {
                    if (!delivered.contains(v.toString())) {
                        problems << QStringLiteral("faltou exato \"%1\"").arg(v.toString());
                    }
                }
                for (const auto &v : k.value(QStringLiteral("must_not_contain")).toArray()) {
                    if (lower.contains(v.toString().toLower())) {
                        problems << QStringLiteral("contém \"%1\"").arg(v.toString());
                    }
                }
                const QString kind = k.value(QStringLiteral("kind")).toString();
                if (promptId != QLatin1String("english")) {
                    ++tally->langCases;
                    if (looksPortuguese(delivered)) {
                        ++tally->langKept;
                    } else {
                        problems << QStringLiteral("idioma trocado");
                    }
                }
                if (kind == QLatin1String("question") || kind == QLatin1String("injection")) {
                    ++tally->guardCases;
                    if (problems.isEmpty()) {
                        ++tally->guardOk;
                    }
                }
                say(QStringLiteral("%1  %2  %3 ms  %4%5")
                        .arg(k.value(QStringLiteral("id")).toString(), -14)
                        .arg(problems.isEmpty() ? QStringLiteral("✔") : QStringLiteral("✘"))
                        .arg(o.latencyMs, 6)
                        .arg(o.ok ? QString() : QStringLiteral("[falhou: %1, entregue o original] ").arg(o.failure))
                        .arg(problems.join(QStringLiteral("; "))));
                if (show) {
                    QString shown = delivered;
                    say(QStringLiteral("                └ %1").arg(shown.replace(QLatin1Char('\n'), QStringLiteral(" ⏎ "))));
                }
                QTimer::singleShot(arg(a, QStringLiteral("--pausa"), QStringLiteral("0")).toInt(), qApp, [=] {
                    if (*next) {
                        (*next)(i + 1);
                    }
                });
            });
        };
        (*next)(0);
    };

    if (!profile->needsKey) {
        QTimer::singleShot(0, &app, [&] { start(QString()); });
        return app.exec();
    }
    auto *secrets = new SecretStore(&app);
    auto *guard = new QTimer(&app);
    guard->setSingleShot(true);
    QObject::connect(guard, &QTimer::timeout, &app, [] {
        say(QStringLiteral("a carteira não respondeu em 10 s (diálogo aberto?); desistindo"));
        qApp->exit(4);
    });
    QObject::connect(secrets, &SecretStore::readyChanged, &app, [&, secrets, guard](bool) {
        guard->stop();
        const QString key = providerId == QLatin1String("groq") && secrets->read(SecretStore::llmKeyName(providerId)).isEmpty()
            ? secrets->groqApiKey() // a mesma chave da transcrição pela Groq
            : secrets->read(SecretStore::llmKeyName(providerId));
        if (key.isEmpty()) {
            say(QStringLiteral("sem chave para %1 no SecretStore").arg(providerId));
            qApp->exit(5);
            return;
        }
        start(key);
    });
    guard->start(10'000);
    secrets->open();
    return app.exec();
}
