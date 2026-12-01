/*
 * surr-probe-history — o histórico sem precisar do sqlite3.
 *
 *   surr-probe-history               contagem por estado e o último registro (sem o texto)
 *   surr-probe-history --last-text   só o texto final do último registro
 *   surr-probe-history --json N      os N registros mais recentes, em JSON (com texto)
 *
 * Lê ~/.local/share/surr (ou o XDG_DATA_HOME em uso). Só leitura.
 */
#include "HistoryStore.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFile>
#include <QJsonObject>

#include <cstdio>

using namespace surr;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments().mid(1);
    // Sonda só lê: sem banco, não cria um (rodada fora de um XDG isolado,
    // criava um histórico vazio na pasta real — medido em 2026-12-01).
    if (!QFile::exists(HistoryStore::defaultDirectory() + QStringLiteral("/history.sqlite3"))) {
        std::printf("total: 0 (sem banco em %s)\n", qPrintable(HistoryStore::defaultDirectory()));
        return 0;
    }
    HistoryStore store;
    if (!store.open()) {
        std::fprintf(stderr, "não foi possível abrir o histórico: %s\n", qPrintable(store.lastError()));
        return 1;
    }
    if (args.value(0) == QLatin1String("--last-text")) {
        const QList<HistoryEntry> last = store.list({}, 0, 1);
        if (last.isEmpty()) {
            return 1;
        }
        std::printf("%s\n", qPrintable(last.first().finalText.isEmpty() ? last.first().rawText : last.first().finalText));
        return 0;
    }
    if (args.value(0) == QLatin1String("--json")) {
        QJsonArray out;
        for (const HistoryEntry &e : store.list({}, 0, args.value(1, QStringLiteral("10")).toInt())) {
            out.append(QJsonObject{{QStringLiteral("id"), e.id},
                                   {QStringLiteral("createdAt"), e.createdAt.toString(Qt::ISODateWithMs)},
                                   {QStringLiteral("status"), e.status},
                                   {QStringLiteral("provider"), e.provider},
                                   {QStringLiteral("model"), e.model},
                                   {QStringLiteral("rawText"), e.rawText},
                                   {QStringLiteral("finalText"), e.finalText},
                                   {QStringLiteral("postProcessed"), e.postProcessed},
                                   {QStringLiteral("llmProvider"), e.llmProvider},
                                   {QStringLiteral("durationMs"), e.durationMs},
                                   {QStringLiteral("speechMs"), e.speechMs},
                                   {QStringLiteral("latencyMs"), e.latencyMs},
                                   {QStringLiteral("audioFile"), e.audioFile},
                                   {QStringLiteral("error"), e.error}});
        }
        std::printf("%s\n", QJsonDocument(out).toJson(QJsonDocument::Indented).constData());
        return 0;
    }
    for (const char *s : {"ok", "failed", "no_speech"}) {
        HistoryFilter f;
        f.status = QString::fromLatin1(s);
        std::printf("%s: %d\n", s, store.count(f));
    }
    std::printf("total: %d (esquema v%d%s)\n", store.count({}), store.schemaVersion(),
                store.isReadOnly() ? ", só leitura" : "");
    const QList<HistoryEntry> last = store.list({}, 0, 1);
    if (!last.isEmpty()) {
        const HistoryEntry &e = last.first();
        std::printf("último: #%lld %s %s/%s %s, %lld ms de áudio, %lld ms de fala, %lld caracteres, áudio %s\n",
                    e.id, qPrintable(e.createdAt.toString(Qt::ISODate)), qPrintable(e.provider), qPrintable(e.model),
                    qPrintable(e.status), e.durationMs, e.speechMs, qlonglong(e.finalText.size()),
                    e.audioFile.isEmpty() ? "não guardado" : "guardado");
    }
    return 0;
}
