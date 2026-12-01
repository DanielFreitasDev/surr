/*
 * surr-engine — o motor de transcrição local do surr, em processo separado.
 *
 * Por que outro processo (decisão D2 do plano 0.2): um travamento do driver de
 * vídeo ou um assert da ggml mata só este filho, e o daemon continua segurando
 * o atalho e a sessão do portal; encerrar o processo é o único jeito garantido
 * de devolver a VRAM; e a thread principal do daemon nunca bloqueia.
 *
 * Protocolo (Apêndice C do plano): uma linha de JSON por mensagem, entrada e
 * saída padrão. O áudio vai por caminho de arquivo, nunca pelo canal. A saída
 * de erro é só log técnico — **nunca** o texto transcrito. Um pedido por vez;
 * `cancel` pode chegar a qualquer momento. O processo sai quando a entrada
 * fecha ou quando o pai morre.
 */

#include "Engine.h"

#include <transcribe.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>

#include "Wav.h"

#ifndef SURR_ENGINE_VAD_MODEL
#define SURR_ENGINE_VAD_MODEL ""
#endif
#ifndef SURR_ENGINE_VAD_MODEL_SOURCE
#define SURR_ENGINE_VAD_MODEL_SOURCE ""
#endif

namespace {

using surr::engine::Engine;

std::mutex g_outMutex;

void writeLine(const QJsonObject &obj)
{
    const QByteArray line = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    std::lock_guard<std::mutex> lock(g_outMutex);
    std::fwrite(line.constData(), 1, size_t(line.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

void logLine(const char *level, const std::string &msg)
{
    std::fprintf(stderr, "surr-engine %s: %s\n", level, msg.c_str());
}

/// Só avisos e erros da biblioteca, e só a mensagem técnica: a `transcribe.cpp`
/// não registra texto transcrito nesses níveis.
void libraryLog(transcribe_log_level level, const char *msg, void *)
{
    if ((level != TRANSCRIBE_LOG_LEVEL_WARN && level != TRANSCRIBE_LOG_LEVEL_ERROR) || !msg) {
        return;
    }
    std::string text(msg);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    logLine(level == TRANSCRIBE_LOG_LEVEL_ERROR ? "erro" : "aviso", text);
}

std::string resolveVadModel(const std::string &fromArgs)
{
    std::vector<std::string> candidates;
    if (!fromArgs.empty()) {
        candidates.push_back(fromArgs);
    }
    if (const char *env = std::getenv("SURR_VAD_MODEL")) {
        candidates.emplace_back(env);
    }
    candidates.emplace_back(SURR_ENGINE_VAD_MODEL);
    candidates.emplace_back(SURR_ENGINE_VAD_MODEL_SOURCE);
    for (const auto &c : candidates) {
        if (!c.empty() && ::access(c.c_str(), R_OK) == 0) {
            return c;
        }
    }
    return fromArgs.empty() ? std::string(SURR_ENGINE_VAD_MODEL) : fromArgs;
}

QJsonObject withId(QJsonObject reply, const QJsonValue &id)
{
    reply.insert(QStringLiteral("id"), id);
    return reply;
}

/// Gera silêncio e ruído branco e confere o VAD: zero segmentos nos dois, e
/// pelo menos um no clipe de fala, quando houver um.
int selftest(Engine &engine, const std::string &speechWav)
{
    const std::string dir = std::string(std::getenv("XDG_RUNTIME_DIR") ? std::getenv("XDG_RUNTIME_DIR") : "/tmp");
    const std::string silencePath = dir + "/surr-engine-selftest-silencio-" + std::to_string(::getpid()) + ".wav";
    const std::string noisePath = dir + "/surr-engine-selftest-ruido-" + std::to_string(::getpid()) + ".wav";

    std::vector<float> silence(16000 * 3, 0.0f);
    std::vector<float> noise(16000 * 3);
    uint32_t state = 12345;
    for (float &v : noise) {
        state = state * 1664525u + 1013904223u; // gerador determinístico
        v = (float((state >> 8) & 0xFFFF) / 32768.0f - 1.0f) * 0.05f;
    }
    std::string err;
    surr::engine::writeWav(silencePath, silence.data(), silence.size(), err);
    surr::engine::writeWav(noisePath, noise.data(), noise.size(), err);

    auto segmentsOf = [&](const std::string &path) -> int {
        QJsonObject req{{QStringLiteral("wav"), QString::fromStdString(path)}};
        const QJsonObject r = engine.vad(req);
        if (!r.value(QStringLiteral("ok")).toBool()) {
            logLine("erro", QJsonDocument(r).toJson(QJsonDocument::Compact).toStdString());
            return -1;
        }
        return int(r.value(QStringLiteral("segments")).toArray().size());
    };

    const int s = segmentsOf(silencePath);
    const int n = segmentsOf(noisePath);
    ::unlink(silencePath.c_str());
    ::unlink(noisePath.c_str());
    std::printf("silêncio: %d segmento(s)\n", s);
    std::printf("ruído: %d segmento(s)\n", n);
    bool ok = s == 0 && n == 0;
    if (!speechWav.empty()) {
        const int f = segmentsOf(speechWav);
        std::printf("fala: %d segmento(s)\n", f);
        ok = ok && f >= 1;
    }
    std::printf("%s\n", ok ? "autoteste OK" : "autoteste FALHOU");
    return ok ? 0 : 1;
}

struct Queue {
    std::mutex mutex;
    std::condition_variable cv;
    std::optional<QJsonObject> pending;
    bool busy = false;
    bool closing = false;
};

} // namespace

int main(int argc, char **argv)
{
    // Pai morreu: este processo morre junto. Sem isto, um daemon derrubado
    // deixaria um motor órfão segurando gigabytes de VRAM.
    ::prctl(PR_SET_PDEATHSIG, SIGTERM);
    if (::getppid() == 1) {
        return 0;
    }

    std::string accelerator = "auto";
    std::string vadArg;
    std::string selftestSpeech;
    bool doSelftest = false;
    bool listDevices = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--accelerator" && i + 1 < argc) {
            accelerator = argv[++i];
        } else if (a == "--vad-model" && i + 1 < argc) {
            vadArg = argv[++i];
        } else if (a == "--selftest") {
            doSelftest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                selftestSpeech = argv[++i];
            }
        } else if (a == "--devices") {
            listDevices = true;
        } else if (a == "--version") {
            std::printf("surr-engine (transcribe.cpp %s)\n", transcribe_version());
            return 0;
        } else if (a == "--help" || a == "-h") {
            std::printf("uso: surr-engine [--accelerator auto|gpu|cpu] [--vad-model <gguf>]\n"
                        "                 [--devices] [--selftest [fala.wav]] [--version]\n"
                        "Sem opções de modo, fala o protocolo JSON por linha na entrada e saída padrão.\n");
            return 0;
        } else {
            std::fprintf(stderr, "opção desconhecida: %s\n", a.c_str());
            return 2;
        }
    }
    if (accelerator != "auto" && accelerator != "gpu" && accelerator != "cpu") {
        std::fprintf(stderr, "acelerador inválido: %s\n", accelerator.c_str());
        return 2;
    }

    transcribe_log_set(libraryLog, nullptr);
    Engine engine(accelerator != "cpu", resolveVadModel(vadArg));

    if (listDevices) {
        const QJsonObject h = engine.hello();
        std::printf("%s\n", QJsonDocument(h).toJson(QJsonDocument::Indented).constData());
        return 0;
    }
    if (doSelftest) {
        return selftest(engine, selftestSpeech);
    }

    Queue q;

    // Leitura numa thread própria: assim um `cancel` chega mesmo com a
    // transcrição em curso na thread de trabalho.
    std::thread reader([&] {
        std::string line;
        while (std::getline(std::cin, line)) {
            QJsonParseError perr;
            const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(line), &perr);
            if (!doc.isObject()) {
                writeLine(QJsonObject{{QStringLiteral("ok"), false},
                                      {QStringLiteral("error"),
                                       QJsonObject{{QStringLiteral("code"), QStringLiteral("bad_request")},
                                                   {QStringLiteral("message"), QStringLiteral("linha não é um objeto JSON")}}}});
                continue;
            }
            const QJsonObject req = doc.object();
            const QString op = req.value(QStringLiteral("op")).toString();
            if (op == QLatin1String("cancel")) {
                engine.abortFlag = true;
                writeLine(withId(QJsonObject{{QStringLiteral("ok"), true}}, req.value(QStringLiteral("id"))));
                continue;
            }
            std::unique_lock<std::mutex> lock(q.mutex);
            if (q.busy || q.pending) {
                lock.unlock();
                writeLine(withId(QJsonObject{{QStringLiteral("ok"), false},
                                             {QStringLiteral("error"),
                                              QJsonObject{{QStringLiteral("code"), QStringLiteral("busy")},
                                                          {QStringLiteral("message"), QStringLiteral("um pedido por vez")}}}},
                                 req.value(QStringLiteral("id"))));
                continue;
            }
            q.pending = req;
            q.cv.notify_one();
        }
        // Entrada fechou: o daemon foi embora. Interrompe o que estiver em
        // curso e encerra.
        engine.abortFlag = true;
        std::lock_guard<std::mutex> lock(q.mutex);
        q.closing = true;
        q.cv.notify_one();
    });

    for (;;) {
        QJsonObject req;
        {
            std::unique_lock<std::mutex> lock(q.mutex);
            q.cv.wait(lock, [&] { return q.pending.has_value() || q.closing; });
            if (q.closing && !q.pending) {
                break;
            }
            req = *q.pending;
            q.pending.reset();
            q.busy = true;
        }
        const QString op = req.value(QStringLiteral("op")).toString();
        QJsonObject reply;
        if (op == QLatin1String("hello")) {
            reply = engine.hello();
        } else if (op == QLatin1String("vad")) {
            reply = engine.vad(req);
        } else if (op == QLatin1String("load")) {
            reply = engine.load(req);
        } else if (op == QLatin1String("transcribe")) {
            reply = engine.transcribe(req);
        } else if (op == QLatin1String("unload")) {
            reply = engine.unload();
        } else {
            reply = QJsonObject{{QStringLiteral("ok"), false},
                                {QStringLiteral("error"),
                                 QJsonObject{{QStringLiteral("code"), QStringLiteral("bad_request")},
                                             {QStringLiteral("message"), QStringLiteral("operação desconhecida")}}}};
        }
        reply.insert(QStringLiteral("op"), op);
        // Livre ANTES de responder: quem recebe a resposta pode mandar o
        // próximo pedido na mesma hora (o LocalProvider faz load → transcribe
        // no callback), e com a ordem inversa a leitura às vezes ainda via
        // "ocupado" e devolvia busy (11 de 5000 no teste
        // chainedRequestsAreNeverBusy; achado da revisão da 0.2).
        bool closing = false;
        {
            std::lock_guard<std::mutex> lock(q.mutex);
            q.busy = false;
            closing = q.closing;
        }
        writeLine(withId(reply, req.value(QStringLiteral("id"))));
        if (closing) {
            break;
        }
    }

    // A thread de leitura pode estar parada no getline; com a entrada já
    // fechada ela termina sozinha, senão o processo sai do mesmo jeito.
    if (reader.joinable()) {
        reader.detach();
    }
    engine.unload();
    std::fflush(stdout);
    std::_Exit(0);
}
