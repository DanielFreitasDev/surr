/*
 * surr-probe-models — os modelos locais pela mesma via que o surr usa.
 *
 *   surr-probe-models list                 catálogo e estado de cada modelo
 *   surr-probe-models download <id>        baixa (ou retoma) pelo ModelDownloader
 *   surr-probe-models import <arquivo>     copia para a pasta se a soma bater
 *
 * Usa ~/.local/share/surr/models (ou $SURR_MODELS_DIR). Não precisa de sessão
 * gráfica nem do daemon.
 */
#include "ModelCatalog.h"
#include "ModelDownloader.h"
#include "ModelStore.h"
#include "ProxyResolver.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QTextStream>
#include <QTimer>

#include <cstdio>

using namespace surr;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments().mid(1);
    QTextStream out(stdout);
    if (args.isEmpty()) {
        out << "uso: surr-probe-models list | download <id> | import <arquivo>\n";
        return 2;
    }
    ProxyResolver::applyToApplication();

    const QString dir = qEnvironmentVariableIsSet("SURR_MODELS_DIR")
        ? qEnvironmentVariable("SURR_MODELS_DIR")
        : ModelStore::defaultDirectory();
    ModelStore store(ModelCatalog::builtin(), dir);
    const ModelCatalog &catalog = store.catalog();
    if (!catalog.validate().isEmpty()) {
        out << "catálogo inválido:\n" << catalog.validate().join(QLatin1Char('\n')) << '\n';
        return 1;
    }
    store.refresh();

    if (args.first() == QLatin1String("list")) {
        // Espera as conferências pendentes, para o estado sair final.
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, &app, [&] {
            for (const ModelEntry &e : catalog.models()) {
                if (store.state(e.id) == ModelStore::State::Verifying) {
                    return;
                }
            }
            for (const ModelEntry &e : catalog.models()) {
                out << e.id << '\t' << ModelStore::stateName(store.state(e.id)) << '\t' << e.bytes << '\n';
            }
            for (const QString &c : store.customModels()) {
                out << c << "\tready\t(avulso)\n";
            }
            out.flush();
            app.quit();
        });
        poll.start(100);
        return app.exec();
    }

    if (args.first() == QLatin1String("download") && args.size() == 2) {
        const ModelEntry *e = catalog.find(args.at(1));
        if (!e) {
            out << "modelo desconhecido\n";
            return 2;
        }
        QNetworkAccessManager nam;
        ModelDownloader dl(&nam);
        dl.setAllowedHosts(catalog.allowedHosts());
        QElapsedTimer clock;
        clock.start();
        qint64 lastMb = -1;
        int rc = 1;
        QObject::connect(&dl, &ModelDownloader::started, &app, [&](const QString &, qint64 offset) {
            out << "início: " << offset << " bytes já no .part" << (offset > 0 ? " (retomada)" : "") << '\n';
            out.flush();
        });
        QObject::connect(&dl, &ModelDownloader::progress, &app, [&](const QString &, qint64 got, qint64 total) {
            const qint64 mb = got / (50 * 1024 * 1024);
            if (mb != lastMb) {
                lastMb = mb;
                out << "progresso: " << got << " de " << total << '\n';
                out.flush();
            }
        });
        QObject::connect(&dl, &ModelDownloader::finished, &app, [&](const QString &, const QString &path) {
            out << "concluído em " << clock.elapsed() / 1000 << " s; SHA-256 conferido; " << path << '\n';
            store.markVerified(e->id);
            rc = 0;
            app.quit();
        });
        QObject::connect(&dl, &ModelDownloader::failed, &app, [&](const QString &, const QString &code, const QString &msg) {
            out << "falhou: " << code << " — " << msg << '\n';
            app.quit();
        });
        DownloadSpec spec{e->id, e->url(), store.directory(), e->file, e->bytes, e->sha256};
        if (!dl.start(spec)) {
            return 1;
        }
        app.exec();
        return rc;
    }

    if (args.first() == QLatin1String("import") && args.size() == 2) {
        int rc = 1;
        QObject::connect(&store, &ModelStore::imported, &app, [&](const QString &id, bool ok, const QString &msg) {
            out << (ok ? "importado: " : "recusado: ") << id << " — " << msg << '\n';
            rc = ok ? 0 : 1;
            app.quit();
        });
        store.importFile(args.at(1));
        app.exec();
        return rc;
    }

    out << "comando inválido\n";
    return 2;
}
