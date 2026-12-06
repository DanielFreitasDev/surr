/**
 * Audio probe — records 3 s from the microphone and prints what came out.
 * Validates format negotiation, conversion and the WAV header with the real
 * hardware, without depending on a shortcut, the portal or the network.
 */
#include "AudioRecorder.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QFileInfo>
#include <QTimer>

#include <cstdio>

using namespace surr;

static void say(const QString &s) { std::printf("%s\n", qPrintable(s)); std::fflush(stdout); }

int main(int argc, char **argv)
{
    AudioRecorder::selectAudioBackend();
    QCoreApplication app(argc, argv);
    // The core's messages go through i18n(); without a domain KI18n warns on
    // every one of them.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));

    say(QStringLiteral("Available microphones:"));
    for (const auto &[id, name] : AudioRecorder::availableInputs()) {
        say(QStringLiteral("  • %1").arg(name));
    }
    say(QString());

    AudioRecorder recorder;
    if (argc > 1) {
        recorder.setDeviceId(QString::fromUtf8(argv[1]));
    }

    float maxLevel = 0.0f;
    int levelTicks = 0;
    QObject::connect(&recorder, &AudioRecorder::levelChanged, [&](float level) {
        maxLevel = qMax(maxLevel, level);
        if (level > 0.001f) ++levelTicks;
    });

    QObject::connect(&recorder, &AudioRecorder::captureStarted, [](quint64) {
        say(QStringLiteral("Capture live — SPEAK NOW (3 s)…"));
    });
    QObject::connect(&recorder, &AudioRecorder::captureFailed, [](quint64, const QString &m) {
        say(QStringLiteral("FAILED: %1").arg(m));
        qApp->exit(1);
    });
    QObject::connect(&recorder, &AudioRecorder::captureFinished,
                     [&](quint64, const QString &path, double seconds) {
        const QFileInfo info(path);
        say(QString());
        say(QStringLiteral("WAV: %1").arg(path));
        say(QStringLiteral("  duration ..... %1 s").arg(seconds, 0, 'f', 2));
        say(QStringLiteral("  size ......... %1 bytes").arg(info.size()));
        say(QStringLiteral("  permissions .. %1")
                .arg(QString::number(static_cast<uint>(info.permissions()) & 0777, 8)));
        say(QStringLiteral("  max level ... %1 (%2 samples above zero)")
                .arg(maxLevel, 0, 'f', 3).arg(levelTicks));
        say(QStringLiteral("  expected ..... %1 bytes (44 + 16000*2*duration)")
                .arg(44 + int(seconds * 32000)));
        qApp->quit();
    });

    QTimer::singleShot(200, [&] { recorder.start(1); });
    QTimer::singleShot(3400, [&] { recorder.stop(1); });
    QTimer::singleShot(15'000, [] { say(QStringLiteral("timed out")); qApp->exit(2); });

    return app.exec();
}
