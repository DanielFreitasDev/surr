#include "AudioRecorder.h"

#include "AudioEngine.h"
#include "SurrDebug.h"

#include <QDir>
#include <QMediaDevices>
#include <QStandardPaths>
#include <QThread>
#include <QtEnvironmentVariables>

namespace surr {

struct AudioRecorder::Private {
    QThread *thread = nullptr;
    AudioEngine *engine = nullptr;
    QString deviceId;
    QString currentPath;
};

AudioRecorder::AudioRecorder(QObject *parent) : QObject(parent), d(new Private)
{
    d->thread = new QThread;
    d->thread->setObjectName(QStringLiteral("surr-audio"));

    // No parent: a QObject with a parent cannot be moved to another thread.
    d->engine = new AudioEngine;
    d->engine->moveToThread(d->thread);
    connect(d->thread, &QThread::finished, d->engine, &QObject::deleteLater);

    // Queued connections because they cross threads: that is what keeps the
    // QAudioSource confined to the audio thread.
    connect(d->engine, &AudioEngine::captureStarted, this, &AudioRecorder::captureStarted);
    connect(d->engine, &AudioEngine::captureFailed, this, &AudioRecorder::captureFailed);
    connect(d->engine, &AudioEngine::captureFinished, this, &AudioRecorder::captureFinished);
    connect(d->engine, &AudioEngine::levelChanged, this, &AudioRecorder::levelChanged);

    d->thread->start();
}

AudioRecorder::~AudioRecorder()
{
    d->thread->quit();
    // Bounded wait: hanging the logout is worse than losing a recording.
    if (!d->thread->wait(2000)) {
        qCWarning(SURR_AUDIO) << "the audio thread did not stop in time";
        d->thread->terminate();
        d->thread->wait(500);
    }
    delete d->thread;
    delete d;
}

void AudioRecorder::setDeviceId(const QString &id) { d->deviceId = id; }
QString AudioRecorder::deviceId() const { return d->deviceId; }
QString AudioRecorder::currentPath() const { return d->currentPath; }

QList<QPair<QString, QString>> AudioRecorder::availableInputs()
{
    QList<QPair<QString, QString>> result;
    const auto inputs = QMediaDevices::audioInputs();
    result.reserve(inputs.size());
    for (const QAudioDevice &device : inputs) {
        result.append({QString::fromUtf8(device.id()), device.description()});
    }
    return result;
}

void AudioRecorder::selectAudioBackend()
{
    // Qt 6.10's native PipeWire backend (the default) only lists a microphone
    // after reading its formats, and the microphone of an A2DP Bluetooth
    // headset is a WirePlumber loopback with nothing connected behind it,
    // which never answers. The headset disappears from the list, and so it
    // never records, to the point that WirePlumber switches to HFP. Measured
    // with a loopback like the one in bluez.lua: PipeWire advertises the node,
    // the native backend hides it, PulseAudio (served by pipewire-pulse) lists
    // it. The ids (node.name) are the same in both, so the saved microphone
    // stays valid.
    //
    // Whoever already set the variable in the environment decides.
    if (qEnvironmentVariableIsEmpty("QT_AUDIO_BACKEND")) {
        qputenv("QT_AUDIO_BACKEND", "pulseaudio");
    }
}

void AudioRecorder::start(quint64 runId)
{
    // One file per cycle, in the user's private runtime directory.
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
        + QStringLiteral("/surr");
    QDir().mkpath(dir);
    d->currentPath = QStringLiteral("%1/dictation-%2.wav").arg(dir).arg(runId);

    QMetaObject::invokeMethod(d->engine, "start", Qt::QueuedConnection,
                              Q_ARG(quint64, runId), Q_ARG(QString, d->deviceId),
                              Q_ARG(QString, d->currentPath));
}

void AudioRecorder::muteUntil(qint64 epochMs)
{
    QMetaObject::invokeMethod(d->engine, "muteUntil", Qt::QueuedConnection, Q_ARG(qint64, epochMs));
}

void AudioRecorder::stop(quint64 runId)
{
    QMetaObject::invokeMethod(d->engine, "stop", Qt::QueuedConnection, Q_ARG(quint64, runId));
}

void AudioRecorder::abort(quint64 runId)
{
    QMetaObject::invokeMethod(d->engine, "abort", Qt::QueuedConnection, Q_ARG(quint64, runId));
}

} // namespace surr
