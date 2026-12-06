/**
 * Transcription probe — sends a WAV to the provider and prints the result.
 * Validates the proxy, KWallet, multipart and reading the response against
 * the real service.
 *
 * Usage: ./surr-probe-transcribe <file.wav> [groq|cepify|local] [vocabulary]
 * The vocabulary goes as `prompt` on Groq and as `hotwords` on the custom
 * server, like the daemon does; it serves to measure the spelling with and
 * without it.
 *
 * `local` uses the engine (`surr-engine`) and the model from `surrrc`
 * (`Local/model`, `Local/accelerator`), without opening the wallet: there is
 * no key to read.
 */
#include "CepifyProvider.h"
#include "EnginePaths.h"
#include "LocalProvider.h"
#include "ModelStore.h"
#include "GroqProvider.h"
#include "ProxyResolver.h"
#include "SecretStore.h"
#include "Settings.h"
#include "TextReplacer.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QTimer>

#include <cstdio>

using namespace surr;

static void say(const QString &s) { std::printf("%s\n", qPrintable(s)); std::fflush(stdout); }

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // The core's messages go through i18n(); without a domain KI18n warns on
    // every one of them.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
    QCoreApplication::setApplicationName(QStringLiteral("surr"));

    if (argc < 2) {
        say(QStringLiteral("usage: surr-probe-transcribe <file.wav> [groq|cepify|local] [vocabulary]"));
        return 2;
    }
    const QString wav = QString::fromUtf8(argv[1]);
    const QString which = argc > 2 ? QString::fromUtf8(argv[2]) : QStringLiteral("groq");
    const QString vocabulary = argc > 3 ? QString::fromUtf8(argv[3]).trimmed() : QString();

    ProxyResolver::applyToApplication();

    auto *nam = new QNetworkAccessManager(&app);

    // Result shared by the three services.
    auto report = [](ITranscriptionProvider *provider) {
        QObject::connect(provider, &ITranscriptionProvider::finished, [](const TranscriptionResult &r) {
            say(QString());
            say(QStringLiteral("=== TRANSCRIPTION OK ==="));
            say(QStringLiteral("  provider ... %1").arg(r.provider));
            say(QStringLiteral("  model ...... %1").arg(r.model));
            say(QStringLiteral("  latency ..... %1 ms").arg(r.latency.count()));
            say(QStringLiteral("  audio ...... %1 bytes").arg(r.audioBytes));
            if (!r.notice.isEmpty()) {
                say(QStringLiteral("  notice ..... %1").arg(r.notice));
            }
            say(QStringLiteral("  text ....... \"%1\"").arg(r.text));
            say(QStringLiteral("  corrected .. \"%1\"").arg(TextReplacer(Settings().replacements()).apply(r.text)));
            qApp->quit();
        });
        QObject::connect(provider, &ITranscriptionProvider::failed, [](const TranscriptionFailure &f) {
            say(QString());
            say(QStringLiteral("=== FAILED ==="));
            say(QStringLiteral("  message .... %1").arg(f.message));
            say(QStringLiteral("  http ....... %1").arg(f.httpStatus));
            say(QStringLiteral("  detail ..... %1").arg(f.detail));
            qApp->exit(1);
        });
    };

    if (which == QLatin1String("local")) {
        Settings settings;
        ModelStore store(ModelCatalog::builtin(), ModelStore::defaultDirectory());
        store.refresh();
        const QString model = settings.localModel();
        auto *p = new LocalProvider(&app);
        p->setEnginePath(EnginePaths::engine());
        p->setModel(model, store.filePath(model));
        p->setAccelerator(settings.localAccelerator());
        p->setThreads(settings.localThreads());
        if (!vocabulary.isEmpty()) {
            p->setVocabulary(vocabulary.split(QLatin1Char(','), Qt::SkipEmptyParts));
        }
        say(QStringLiteral("Provider: %1 — model %2 — accelerator %3 — configured: %4")
                .arg(p->displayName(), model, settings.localAccelerator(),
                     p->isConfigured() ? QStringLiteral("yes") : QStringLiteral("NO")));
        report(p);
        ITranscriptionProvider::Options opts;
        opts.language = settings.language();
        say(QStringLiteral("Sending %1…").arg(wav));
        p->transcribe(wav, opts);
        QTimer::singleShot(300'000, [] { say(QStringLiteral("timed out")); qApp->exit(3); });
        return app.exec();
    }

    auto *secrets = new SecretStore(&app);

    QObject::connect(secrets, &SecretStore::readyChanged, [&](bool) {
        say(QStringLiteral("Wallet: %1")
                .arg(secrets->isUsingFallback() ? QStringLiteral("unavailable (local fallback)")
                                                : QStringLiteral("open")));

        // Imports the key the previous application left in plain text.
        if (!secrets->has(QLatin1String(SecretStore::kGroqKey))
            && !SecretStore::groqKeyComesFromEnvironment()) {
            const QString legacy = SecretStore::findLegacyGroqKey();
            if (!legacy.isEmpty() && secrets->write(QLatin1String(SecretStore::kGroqKey), legacy)) {
                say(QStringLiteral("Groq key imported from sussurro into KWallet."));
            }
        }

        ITranscriptionProvider *provider = nullptr;
        if (which == QLatin1String("cepify")) {
            auto *p = new CepifyProvider(nam, &app);
            // The address has no default in the code; it comes from the app's own surrrc.
            p->setBaseUrl(Settings().cepifyBaseUrl());
            p->setHotwords(vocabulary);
            p->setApiKey(secrets->read(QLatin1String(SecretStore::kCepifyKey)));
            provider = p;
        } else {
            auto *p = new GroqProvider(nam, &app);
            p->setApiKey(secrets->groqApiKey());
            provider = p;
        }

        say(QStringLiteral("Provider: %1 — configured: %2")
                .arg(provider->displayName(),
                     provider->isConfigured() ? QStringLiteral("yes") : QStringLiteral("NO")));

        report(provider);

        ITranscriptionProvider::Options opts;
        opts.language = QStringLiteral("pt");
        if (which == QLatin1String("groq")) {
            opts.prompt = vocabulary;
        }
        say(QStringLiteral("Sending %1…").arg(wav));
        provider->transcribe(wav, opts);
    });

    secrets->open();
    QTimer::singleShot(120'000, [] { say(QStringLiteral("timed out")); qApp->exit(3); });
    return app.exec();
}
