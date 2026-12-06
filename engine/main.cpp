/*
 * surr-engine: surr's local transcription engine, in a separate process.
 *
 * Why another process (decision D2 of the 0.2 plan): a video driver hang or a
 * ggml assert kills only this child, and the daemon keeps holding the shortcut
 * and the portal session; ending the process is the only guaranteed way to
 * give the VRAM back; and the daemon's main thread never blocks.
 *
 * Protocol (Appendix C of the plan): one line of JSON per message, on standard
 * input and output. Audio goes by file path, never through the channel. The
 * standard error is a technical log only, **never** the transcribed text. One
 * request at a time; `cancel` can arrive at any moment. The process exits when
 * the input closes or when the parent dies.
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

/// Only the library's warnings and errors, and only the technical message:
/// `transcribe.cpp` does not log transcribed text at these levels.
void libraryLog(transcribe_log_level level, const char *msg, void *)
{
    if ((level != TRANSCRIBE_LOG_LEVEL_WARN && level != TRANSCRIBE_LOG_LEVEL_ERROR) || !msg) {
        return;
    }
    std::string text(msg);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    logLine(level == TRANSCRIBE_LOG_LEVEL_ERROR ? "error" : "warning", text);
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

/// Generates silence and white noise and checks the VAD: zero segments in both,
/// and at least one in the speech clip, when there is one.
int selftest(Engine &engine, const std::string &speechWav)
{
    const std::string dir = std::string(std::getenv("XDG_RUNTIME_DIR") ? std::getenv("XDG_RUNTIME_DIR") : "/tmp");
    const std::string silencePath = dir + "/surr-engine-selftest-silence-" + std::to_string(::getpid()) + ".wav";
    const std::string noisePath = dir + "/surr-engine-selftest-noise-" + std::to_string(::getpid()) + ".wav";

    std::vector<float> silence(16000 * 3, 0.0f);
    std::vector<float> noise(16000 * 3);
    uint32_t state = 12345;
    for (float &v : noise) {
        state = state * 1664525u + 1013904223u; // deterministic generator
        v = (float((state >> 8) & 0xFFFF) / 32768.0f - 1.0f) * 0.05f;
    }
    std::string err;
    surr::engine::writeWav(silencePath, silence.data(), silence.size(), err);
    surr::engine::writeWav(noisePath, noise.data(), noise.size(), err);

    auto segmentsOf = [&](const std::string &path) -> int {
        QJsonObject req{{QStringLiteral("wav"), QString::fromStdString(path)}};
        const QJsonObject r = engine.vad(req);
        if (!r.value(QStringLiteral("ok")).toBool()) {
            logLine("error", QJsonDocument(r).toJson(QJsonDocument::Compact).toStdString());
            return -1;
        }
        return int(r.value(QStringLiteral("segments")).toArray().size());
    };

    const int s = segmentsOf(silencePath);
    const int n = segmentsOf(noisePath);
    ::unlink(silencePath.c_str());
    ::unlink(noisePath.c_str());
    std::printf("silence: %d segment(s)\n", s);
    std::printf("noise: %d segment(s)\n", n);
    bool ok = s == 0 && n == 0;
    if (!speechWav.empty()) {
        const int f = segmentsOf(speechWav);
        std::printf("speech: %d segment(s)\n", f);
        ok = ok && f >= 1;
    }
    std::printf("%s\n", ok ? "selftest OK" : "selftest FAILED");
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
    // Parent died: this process dies with it. Without this, a killed daemon
    // would leave an orphaned engine holding gigabytes of VRAM.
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
            std::printf("usage: surr-engine [--accelerator auto|gpu|cpu] [--vad-model <gguf>]\n"
                        "                  [--devices] [--selftest [speech.wav]] [--version]\n"
                        "Without a mode option, it speaks the line-delimited JSON protocol on standard input and output.\n");
            return 0;
        } else {
            std::fprintf(stderr, "unknown option: %s\n", a.c_str());
            return 2;
        }
    }
    if (accelerator != "auto" && accelerator != "gpu" && accelerator != "cpu") {
        std::fprintf(stderr, "invalid accelerator: %s\n", accelerator.c_str());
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

    // Reading on its own thread: this way a `cancel` arrives even with the
    // transcription running on the worker thread.
    std::thread reader([&] {
        std::string line;
        while (std::getline(std::cin, line)) {
            QJsonParseError perr;
            const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(line), &perr);
            if (!doc.isObject()) {
                writeLine(QJsonObject{{QStringLiteral("ok"), false},
                                      {QStringLiteral("error"),
                                       QJsonObject{{QStringLiteral("code"), QStringLiteral("bad_request")},
                                                   {QStringLiteral("message"), QStringLiteral("line is not a JSON object")}}}});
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
                                                          {QStringLiteral("message"), QStringLiteral("one request at a time")}}}},
                                 req.value(QStringLiteral("id"))));
                continue;
            }
            q.pending = req;
            q.cv.notify_one();
        }
        // Input closed: the daemon is gone. Interrupt whatever is running and
        // shut down.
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
                                             {QStringLiteral("message"), QStringLiteral("unknown operation")}}}};
        }
        reply.insert(QStringLiteral("op"), op);
        // Free BEFORE replying: whoever receives the reply may send the next
        // request right away (LocalProvider does load → transcribe in the
        // callback), and with the reverse order the reader would sometimes
        // still see "busy" and return busy (11 of 5000 in the
        // chainedRequestsAreNeverBusy test; a finding of the 0.2 review).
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

    // The reader thread may be stuck in getline; with the input already closed
    // it ends on its own, otherwise the process exits all the same.
    if (reader.joinable()) {
        reader.detach();
    }
    engine.unload();
    std::fflush(stdout);
    std::_Exit(0);
}
