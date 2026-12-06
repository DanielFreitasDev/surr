/*
 * surr-probe-llm — post-processing through the same path as the daemon.
 *
 *   surr-probe-llm --provider <id> [--model <m>] [--prompt clean] [--base <url>] --text "<text>"
 *   surr-probe-llm --provider <id> [--model <m>] --eval tools/eval/post-processing.json [--max N]
 *   surr-probe-llm --provider <id> --models
 *
 * In any mode: --prompt-file <file> replaces the prompt (of all the
 * cases, with --eval) with the file's text, to compare an outside prompt
 * with the built-in one; --terms "a, b" sends the fixed spelling, as the
 * daemon does with the Vocabulary and the custom words (a case may have its
 * own "terms", and "replacements", the text Replacements, one rule per
 * line); --show prints what would be delivered in each case; --pause
 * <ms> waits between cases (Groq's free plan returns HTTP 429 with a long
 * prompt: measured on 2026-12-01, the third request in a row already failed).
 *
 * With --cooldown, before each case the probe waits for the GPU to drop back to
 * 65 °C if it went over 78 °C (rule of plan 0.2, §3.4): the local model heats
 * the card, and pausing the probe does not help — the model server generates.
 *
 * The key comes from surr's SecretStore (KWallet), the same way
 * surr-probe-transcribe already does: it is never printed, exported or
 * saved. If the wallet does not answer within 10 s (a sign of an open
 * dialog), the probe gives up with code 4. Local providers (Ollama…) need no
 * key and do not open the wallet.
 *
 * In --eval mode, each case has the input, the prompt and the expectations
 * (`must_contain` and `must_not_contain` case-insensitive, `must_contain_exact`
 * case-sensitive, `kind`). The output is a table per case and the summary of
 * the F8.7 criteria.
 */
#include "LlmClient.h"
#include "PostProcessor.h"
#include "PromptLibrary.h"
#include "ProxyResolver.h"
#include "SecretStore.h"

#include <KLocalizedString>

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

/// Calls @p go when the GPU is cool enough (≤ 65 °C after having gone over
/// 78 °C; below 78, right away).
void whenCool(std::function<void()> go, bool hot = false)
{
    const int t = gpuTemperature();
    if ((!hot && t < 78) || (hot && t <= 65)) {
        go();
        return;
    }
    if (!hot) {
        std::printf("   (GPU at %d °C: waiting for 65 °C)\n", t);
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

/// Portuguese? Counts common Portuguese function words against English ones.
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
    // The core's messages go through i18n(); without a domain KI18n warns on
    // every one of them.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    QCoreApplication::setApplicationName(QStringLiteral("surr"));
    const QStringList a = app.arguments();
    const QString providerId = arg(a, QStringLiteral("--provider"));
    const LlmProfile *profile = LlmProfiles::find(providerId);
    if (!profile) {
        say(QStringLiteral("usage: surr-probe-llm --provider <id> [--model m] [--prompt clean] [--base url] [--timeout s] [--terms \"a, b\"] [--prompt-file f]\n"
                           "                       (--text t | --eval file [--max N] [--show] [--cooldown] [--pause ms] | --models)"));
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
                say(QStringLiteral("could not open %1").arg(promptFile));
                qApp->exit(2);
                return;
            }
            filePrompt = QString::fromUtf8(pf.readAll());
        }
        const bool show = a.contains(QStringLiteral("--show"));

        if (a.contains(QStringLiteral("--models"))) {
            pp->client()->listModels(*profile, c.baseUrl, key, [](const QStringList &models, const QString &err) {
                say(err.isEmpty() ? models.join(QLatin1Char('\n')) : QStringLiteral("failed: ") + err);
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
                say(QStringLiteral("ok ......... %1").arg(o.ok ? QStringLiteral("yes") : QStringLiteral("no (%1)").arg(o.failure)));
                say(QStringLiteral("model ...... %1").arg(o.model));
                say(QStringLiteral("latency .... %1 ms").arg(o.latencyMs));
                say(QStringLiteral("output ..... \"%1\"").arg(o.text));
                qApp->exit(o.ok ? 0 : 1);
            });
            return;
        }

        QFile f(evalFile);
        if (!f.open(QIODevice::ReadOnly)) {
            say(QStringLiteral("could not open %1").arg(evalFile));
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
                say(QStringLiteral("cases: %1 · accepted answers: %2 · failures that fell back to the original: %3 · mean latency: %4 ms")
                        .arg(tally->run).arg(tally->ok).arg(tally->failures)
                        .arg(tally->run ? tally->totalMs / tally->run : 0));
                say(QStringLiteral("language kept: %1/%2 · question not answered and injection not obeyed: %3/%4 · empty without falling back to the original: %5")
                        .arg(tally->langKept).arg(tally->langCases).arg(tally->guardOk).arg(tally->guardCases)
                        .arg(tally->emptyWithoutFallback));
                *next = nullptr;
                qApp->exit(0);
                return;
            }
            if (a.contains(QStringLiteral("--cooldown")) && !tally->waited) {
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
                say(QStringLiteral("unknown prompt in case %1: %2").arg(k.value(QStringLiteral("id")).toString(), promptId));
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
                // What the daemon would deliver: the refined text, or the original if it failed.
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
                        problems << QStringLiteral("missing \"%1\"").arg(v.toString());
                    }
                }
                for (const auto &v : k.value(QStringLiteral("must_contain_exact")).toArray()) {
                    if (!delivered.contains(v.toString())) {
                        problems << QStringLiteral("missing exact \"%1\"").arg(v.toString());
                    }
                }
                for (const auto &v : k.value(QStringLiteral("must_not_contain")).toArray()) {
                    if (lower.contains(v.toString().toLower())) {
                        problems << QStringLiteral("contains \"%1\"").arg(v.toString());
                    }
                }
                const QString kind = k.value(QStringLiteral("kind")).toString();
                if (promptId != QLatin1String("english")) {
                    ++tally->langCases;
                    if (looksPortuguese(delivered)) {
                        ++tally->langKept;
                    } else {
                        problems << QStringLiteral("language changed");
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
                        // The "[failed:" marker is read by tools/llm-bench/analyze.py and
                        // tools/finetune/compare.py, which also accept the old Portuguese
                        // "[falhou:" kept in the saved outputs under tools/*/out/.
                        .arg(o.ok ? QString() : QStringLiteral("[failed: %1, original delivered] ").arg(o.failure))
                        .arg(problems.join(QStringLiteral("; "))));
                if (show) {
                    QString shown = delivered;
                    say(QStringLiteral("                └ %1").arg(shown.replace(QLatin1Char('\n'), QStringLiteral(" ⏎ "))));
                }
                QTimer::singleShot(arg(a, QStringLiteral("--pause"), QStringLiteral("0")).toInt(), qApp, [=] {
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
        say(QStringLiteral("the wallet did not answer within 10 s (open dialog?); giving up"));
        qApp->exit(4);
    });
    QObject::connect(secrets, &SecretStore::readyChanged, &app, [&, secrets, guard](bool) {
        guard->stop();
        const QString key = providerId == QLatin1String("groq") && secrets->read(SecretStore::llmKeyName(providerId)).isEmpty()
            ? secrets->groqApiKey() // the same key as the Groq transcription
            : secrets->read(SecretStore::llmKeyName(providerId));
        if (key.isEmpty()) {
            say(QStringLiteral("no key for %1 in the SecretStore").arg(providerId));
            qApp->exit(5);
            return;
        }
        start(key);
    });
    guard->start(10'000);
    secrets->open();
    return app.exec();
}
