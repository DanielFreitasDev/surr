/**
 * Sonda de transcrição — envia um WAV ao provider e imprime o resultado.
 * Valida proxy, KWallet, multipart e a leitura da resposta com o serviço real.
 *
 * Uso: ./surr-probe-transcribe <arquivo.wav> [groq|cepify|local] [vocabulário]
 * O vocabulário vai como `prompt` na Groq e como `hotwords` no servidor
 * próprio, igual ao daemon; serve para medir a grafia com e sem ele.
 *
 * `local` usa o motor (`surr-engine`) e o modelo do `surrrc` (`Local/model`,
 * `Local/accelerator`), sem abrir a carteira: não há chave a ler.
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
    QCoreApplication::setApplicationName(QStringLiteral("surr"));

    if (argc < 2) {
        say(QStringLiteral("uso: surr-probe-transcribe <arquivo.wav> [groq|cepify|local] [vocabulário]"));
        return 2;
    }
    const QString wav = QString::fromUtf8(argv[1]);
    const QString which = argc > 2 ? QString::fromUtf8(argv[2]) : QStringLiteral("groq");
    const QString vocabulary = argc > 3 ? QString::fromUtf8(argv[3]).trimmed() : QString();

    ProxyResolver::applyToApplication();

    auto *nam = new QNetworkAccessManager(&app);

    // Resultado comum aos três serviços.
    auto report = [](ITranscriptionProvider *provider) {
        QObject::connect(provider, &ITranscriptionProvider::finished, [](const TranscriptionResult &r) {
            say(QString());
            say(QStringLiteral("=== TRANSCRIÇÃO OK ==="));
            say(QStringLiteral("  provider ... %1").arg(r.provider));
            say(QStringLiteral("  modelo ..... %1").arg(r.model));
            say(QStringLiteral("  latência ... %1 ms").arg(r.latency.count()));
            say(QStringLiteral("  áudio ...... %1 bytes").arg(r.audioBytes));
            if (!r.notice.isEmpty()) {
                say(QStringLiteral("  aviso ...... %1").arg(r.notice));
            }
            say(QStringLiteral("  texto ...... \"%1\"").arg(r.text));
            say(QStringLiteral("  corrigido .. \"%1\"").arg(TextReplacer(Settings().replacements()).apply(r.text)));
            qApp->quit();
        });
        QObject::connect(provider, &ITranscriptionProvider::failed, [](const TranscriptionFailure &f) {
            say(QString());
            say(QStringLiteral("=== FALHOU ==="));
            say(QStringLiteral("  mensagem ... %1").arg(f.message));
            say(QStringLiteral("  http ....... %1").arg(f.httpStatus));
            say(QStringLiteral("  detalhe .... %1").arg(f.detail));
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
        say(QStringLiteral("Provider: %1 — modelo %2 — acelerador %3 — configurado: %4")
                .arg(p->displayName(), model, settings.localAccelerator(),
                     p->isConfigured() ? QStringLiteral("sim") : QStringLiteral("NÃO")));
        report(p);
        ITranscriptionProvider::Options opts;
        opts.language = settings.language();
        say(QStringLiteral("Enviando %1…").arg(wav));
        p->transcribe(wav, opts);
        QTimer::singleShot(300'000, [] { say(QStringLiteral("tempo esgotado")); qApp->exit(3); });
        return app.exec();
    }

    auto *secrets = new SecretStore(&app);

    QObject::connect(secrets, &SecretStore::readyChanged, [&](bool) {
        say(QStringLiteral("Carteira: %1")
                .arg(secrets->isUsingFallback() ? QStringLiteral("indisponível (refúgio local)")
                                                : QStringLiteral("aberta")));

        // Importa a chave que o aplicativo anterior deixou em texto puro.
        if (!secrets->has(QLatin1String(SecretStore::kGroqKey))
            && !SecretStore::groqKeyComesFromEnvironment()) {
            const QString legacy = SecretStore::findLegacyGroqKey();
            if (!legacy.isEmpty() && secrets->write(QLatin1String(SecretStore::kGroqKey), legacy)) {
                say(QStringLiteral("Chave da Groq importada do sussurro para o KWallet."));
            }
        }

        ITranscriptionProvider *provider = nullptr;
        if (which == QLatin1String("cepify")) {
            auto *p = new CepifyProvider(nam, &app);
            // O endereço não tem padrão no código; vem do mesmo surrrc do app.
            p->setBaseUrl(Settings().cepifyBaseUrl());
            p->setHotwords(vocabulary);
            p->setApiKey(secrets->read(QLatin1String(SecretStore::kCepifyKey)));
            provider = p;
        } else {
            auto *p = new GroqProvider(nam, &app);
            p->setApiKey(secrets->groqApiKey());
            provider = p;
        }

        say(QStringLiteral("Provider: %1 — configurado: %2")
                .arg(provider->displayName(),
                     provider->isConfigured() ? QStringLiteral("sim") : QStringLiteral("NÃO")));

        report(provider);

        ITranscriptionProvider::Options opts;
        opts.language = QStringLiteral("pt");
        if (which == QLatin1String("groq")) {
            opts.prompt = vocabulary;
        }
        say(QStringLiteral("Enviando %1…").arg(wav));
        provider->transcribe(wav, opts);
    });

    secrets->open();
    QTimer::singleShot(120'000, [] { say(QStringLiteral("tempo esgotado")); qApp->exit(3); });
    return app.exec();
}
