/*
 * Fake engine for the EngineClient and LocalProvider tests.
 *
 * Speaks the same protocol as surr-engine (one JSON line per message) and
 * obeys the request's `fake` field, to simulate what a real engine only does
 * once in a while:
 *
 *   "slow:<ms>"    answers after <ms> (cancellable)
 *   "hang"         never answers
 *   "crash"        dies without answering
 *   "garbage"      writes garbage before the right answer
 *   "fail:<code>"  answers an error with the given code
 *
 * Environment variables control the rest: SURR_FAKE_TEXT (text returned by
 * `transcribe`), SURR_FAKE_SPEECH_MS (speech measured by `vad`),
 * SURR_FAKE_LOG (file where each received request is noted, one op per line)
 * and SURR_FAKE_CRASH_ON (op that takes the engine down whenever it arrives).
 */
#include <QByteArray>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

namespace {
std::mutex outMutex;
std::atomic<bool> cancelled{false};

void writeLine(const QJsonObject &o)
{
    std::lock_guard<std::mutex> lock(outMutex);
    const QByteArray b = QJsonDocument(o).toJson(QJsonDocument::Compact);
    std::fwrite(b.constData(), 1, size_t(b.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

void note(const QString &op, const QStringList &args)
{
    const QByteArray path = qgetenv("SURR_FAKE_LOG");
    if (path.isEmpty()) {
        return;
    }
    QFile f(QString::fromLocal8Bit(path));
    if (f.open(QIODevice::Append)) {
        f.write((op + QLatin1Char(' ') + args.join(QLatin1Char(' ')) + QLatin1Char('\n')).toUtf8());
    }
}
} // namespace

int main(int argc, char **argv)
{
    QStringList args;
    for (int i = 1; i < argc; ++i) {
        args << QString::fromLocal8Bit(argv[i]);
    }
    std::string line;
    std::thread worker;
    while (std::getline(std::cin, line)) {
        const QJsonObject req = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
        const QString op = req.value(QStringLiteral("op")).toString();
        const QJsonValue id = req.value(QStringLiteral("id"));
        note(op, args);
        if (op == QLatin1String("cancel")) {
            cancelled = true;
            writeLine({{QStringLiteral("id"), id}, {QStringLiteral("ok"), true}});
            continue;
        }
        if (worker.joinable()) {
            worker.join();
        }
        // "op" always crashes; "op@arg" only when the engine started with that
        // argument (e.g. "transcribe@gpu" simulates the video driver dying).
        const QString crashOn = qEnvironmentVariable("SURR_FAKE_CRASH_ON");
        if (!crashOn.isEmpty()) {
            const QString crashOp = crashOn.section(QLatin1Char('@'), 0, 0);
            const QString crashArg = crashOn.section(QLatin1Char('@'), 1);
            if (crashOp == op && (crashArg.isEmpty() || args.contains(crashArg))) {
                std::_Exit(3);
            }
        }
        const QString fake = req.value(QStringLiteral("fake")).toString();
        if (fake == QLatin1String("crash")) {
            std::_Exit(3);
        }
        if (fake == QLatin1String("hang")) {
            continue;
        }
        if (fake == QLatin1String("garbage")) {
            std::lock_guard<std::mutex> lock(outMutex);
            std::fputs("this is not json\n{\"id\": 999999, \"ok\": true}\n{broken\n", stdout);
            std::fflush(stdout);
        }
        cancelled = false;
        worker = std::thread([req, id, op, fake] {
            if (fake.startsWith(QLatin1String("slow:"))) {
                const int ms = fake.mid(5).toInt();
                for (int t = 0; t < ms; t += 10) {
                    if (cancelled) {
                        writeLine({{QStringLiteral("id"), id},
                                   {QStringLiteral("ok"), false},
                                   {QStringLiteral("error"),
                                    QJsonObject{{QStringLiteral("code"), QStringLiteral("cancelled")},
                                                {QStringLiteral("message"), QStringLiteral("aborted")}}}});
                        return;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
            }
            if (fake.startsWith(QLatin1String("fail:"))) {
                writeLine({{QStringLiteral("id"), id},
                           {QStringLiteral("ok"), false},
                           {QStringLiteral("error"),
                            QJsonObject{{QStringLiteral("code"), fake.mid(5)},
                                        {QStringLiteral("message"), QStringLiteral("simulated failure")}}}});
                return;
            }
            QJsonObject reply{{QStringLiteral("id"), id}, {QStringLiteral("ok"), true}, {QStringLiteral("op"), op}};
            if (op == QLatin1String("hello")) {
                reply.insert(QStringLiteral("protocol"), 1);
                reply.insert(QStringLiteral("engine"), QStringLiteral("fake"));
            } else if (op == QLatin1String("load")) {
                reply.insert(QStringLiteral("backend"),
                             req.value(QStringLiteral("accelerator")).toString() == QLatin1String("cpu")
                                 ? QStringLiteral("CPU")
                                 : QStringLiteral("Vulkan1"));
                reply.insert(QStringLiteral("loadMs"), 5);
                reply.insert(QStringLiteral("capabilities"),
                             QJsonObject{{QStringLiteral("vocabulary"), true},
                                         {QStringLiteral("prompt"), false},
                                         {QStringLiteral("timestamps"), true}});
            } else if (op == QLatin1String("vad")) {
                const int speech = qEnvironmentVariableIntValue("SURR_FAKE_SPEECH_MS");
                reply.insert(QStringLiteral("speechMs"), speech);
                reply.insert(QStringLiteral("durationMs"), 2000);
                QJsonArray segs;
                if (speech > 0) {
                    segs.append(QJsonArray{100, 100 + speech});
                    const QString trim = req.value(QStringLiteral("trimTo")).toString();
                    if (!trim.isEmpty()) {
                        QFile::copy(req.value(QStringLiteral("wav")).toString(), trim);
                        reply.insert(QStringLiteral("trimmed"), QJsonObject{{QStringLiteral("path"), trim}});
                    }
                }
                reply.insert(QStringLiteral("segments"), segs);
            } else if (op == QLatin1String("transcribe")) {
                const QString text = qEnvironmentVariableIsSet("SURR_FAKE_TEXT")
                    ? qEnvironmentVariable("SURR_FAKE_TEXT")
                    : QStringLiteral("fake text");
                reply.insert(QStringLiteral("text"), text);
                reply.insert(QStringLiteral("segments"),
                             QJsonArray{QJsonObject{{QStringLiteral("t0"), 0},
                                                    {QStringLiteral("t1"), 1000},
                                                    {QStringLiteral("text"), text}}});
                reply.insert(QStringLiteral("ms"), 3);
                reply.insert(QStringLiteral("backend"), QStringLiteral("CPU"));
            }
            writeLine(reply);
        });
    }
    if (worker.joinable()) {
        worker.join();
    }
    return 0;
}
