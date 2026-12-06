#include "AudioEngine.h"

#include <KLocalizedString>

#include <QDateTime>

#include "SurrDebug.h"

#include <QAudioSource>
#include <QIODevice>
#include <QMediaDevices>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace surr {

namespace {
/// Cadence of the meter. 20 Hz is plenty for the animation to look alive
/// without flooding the UI thread with signals; QML interpolates between samples.
constexpr int kLevelIntervalMs = 50;

/// Floor of the perceptual scale. On a linear scale the bar barely moves
/// with normal voice; measured in the previous application.
constexpr double kFloorDb = -55.0;

/// Cap on the wait for real audio (see onReadyRead). The Bluetooth headset
/// measured delivered zeros for ~1.1 s; without the cap, a truly mute
/// microphone would leave the cycle on "Preparing" forever.
constexpr int kLiveFallbackMs = 2500;

PcmConverter::SampleType toSampleType(QAudioFormat::SampleFormat f)
{
    switch (f) {
    case QAudioFormat::Int16: return PcmConverter::SampleType::Int16;
    case QAudioFormat::Int32: return PcmConverter::SampleType::Int32;
    case QAudioFormat::Float: return PcmConverter::SampleType::Float32;
    default: return PcmConverter::SampleType::Int16;
    }
}

float perceptual(float peak)
{
    if (peak <= 0.0f) {
        return 0.0f;
    }
    const double db = 20.0 * std::log10(static_cast<double>(peak));
    const double norm = (db - kFloorDb) / -kFloorDb;
    return static_cast<float>(std::clamp(norm, 0.0, 1.0));
}
} // namespace

struct AudioEngine::Private {
    QAudioSource *source = nullptr;
    QIODevice *stream = nullptr;
    QTimer *levelTimer = nullptr;
    QTimer *liveFallback = nullptr;

    std::unique_ptr<PcmConverter> converter;
    WavWriter writer;

    quint64 runId = 0;
    bool live = false;
    qint64 muteUntilMs = 0;
    float intervalPeak = 0.0f;
};

AudioEngine::AudioEngine(QObject *parent) : QObject(parent), d(std::make_unique<Private>())
{
    d->levelTimer = new QTimer(this);
    d->levelTimer->setInterval(kLevelIntervalMs);
    connect(d->levelTimer, &QTimer::timeout, this, &AudioEngine::emitLevel);

    d->liveFallback = new QTimer(this);
    d->liveFallback->setSingleShot(true);
    d->liveFallback->setInterval(kLiveFallbackMs);
    connect(d->liveFallback, &QTimer::timeout, this, [this] {
        if (d->source && !d->live) {
            qCInfo(SURR_AUDIO) << "only digital silence after" << kLiveFallbackMs
                               << "ms; going ahead anyway";
            markLive();
        }
    });
}

void AudioEngine::markLive()
{
    d->live = true;
    d->liveFallback->stop();
    Q_EMIT captureStarted(d->runId);
}

AudioEngine::~AudioEngine() { teardown(); }

void AudioEngine::fail(const QString &message)
{
    const quint64 id = d->runId;
    teardown();
    d->writer.discard();
    Q_EMIT captureFailed(id, message);
}

void AudioEngine::muteUntil(qint64 epochMs) { d->muteUntilMs = epochMs; }

void AudioEngine::start(quint64 runId, const QString &deviceId, const QString &wavPath)
{
    if (d->source) {
        teardown();
    }
    d->runId = runId;
    d->live = false;
    d->intervalPeak = 0.0f;

    QAudioDevice device = QMediaDevices::defaultAudioInput();
    if (!deviceId.isEmpty()) {
        const auto inputs = QMediaDevices::audioInputs();
        const auto it = std::find_if(inputs.begin(), inputs.end(), [&](const QAudioDevice &d) {
            return QString::fromUtf8(d.id()) == deviceId;
        });
        // The chosen microphone disappeared (unplugged): falling back to the
        // default is better than refusing to record.
        if (it != inputs.end()) {
            device = *it;
        } else {
            qCWarning(SURR_AUDIO) << "chosen microphone not found; using the default";
        }
    }

    if (device.isNull()) {
        fail(i18n("No microphone available."));
        return;
    }

    // STT target. If the device accepts it, PipeWire converts for us.
    QAudioFormat format;
    format.setSampleRate(PcmConverter::kTargetRate);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);

    if (!device.isFormatSupported(format)) {
        // No microphone on this machine offers 16 kHz mono natively.
        // Capture in the preferred format and convert in-process.
        format = device.preferredFormat();
        qCInfo(SURR_AUDIO) << "target format refused; capturing at"
                           << format.sampleRate() << "Hz" << format.channelCount() << "channels";
    }

    PcmConverter::InputFormat inFmt;
    inFmt.sampleRate = format.sampleRate();
    inFmt.channels = format.channelCount();
    inFmt.type = toSampleType(format.sampleFormat());
    d->converter = std::make_unique<PcmConverter>(inFmt);

    if (!d->writer.open(wavPath, {PcmConverter::kTargetRate, 1, 16})) {
        fail(i18n("Could not create the audio file: %1", d->writer.errorString()));
        return;
    }

    d->source = new QAudioSource(device, format, this);
    connect(d->source, &QAudioSource::stateChanged, this, &AudioEngine::onStateChanged);

    d->stream = d->source->start();
    if (!d->stream) {
        fail(i18n("Could not open the microphone."));
        return;
    }
    connect(d->stream, &QIODevice::readyRead, this, &AudioEngine::onReadyRead);
    d->levelTimer->start();
    d->liveFallback->start();

    qCDebug(SURR_AUDIO) << "capture started, cycle" << runId;
}

void AudioEngine::onStateChanged()
{
    if (!d->source) {
        return;
    }
    const QAudio::Error error = d->source->error();
    if (error != QAudio::NoError && error != QAudio::UnderrunError) {
        // The microphone vanished mid-sentence (USB unplugged, for example).
        qCWarning(SURR_AUDIO) << "device error:" << error;
        fail(i18n("The microphone became unavailable during recording."));
    }
}

void AudioEngine::onReadyRead()
{
    if (!d->stream || !d->converter) {
        return;
    }
    const QByteArray raw = d->stream->readAll();
    if (raw.isEmpty()) {
        return;
    }

    QByteArray pcm = d->converter->convert(raw);
    d->intervalPeak = std::max(d->intervalPeak, d->converter->lastPeak());

    // "Live" is the first non-zero sample, not the first buffer. The
    // Bluetooth headset starts in A2DP, with no microphone, and WirePlumber
    // only switches it to HFP after the recording opens: measured with a
    // Galaxy Buds2 Pro, ~1.1 s of exact zeros before the microphone's first
    // sample. Marking at the first buffer, the capsule said "recording" and
    // the speech in that stretch was lost. A wired microphone never delivers
    // an exact zero (background noise is enough), so nothing changes for them.
    if (!d->live && d->converter->lastPeak() > 0.0f) {
        markLive();
    }

    if (d->muteUntilMs > 0) {
        if (QDateTime::currentMSecsSinceEpoch() < d->muteUntilMs) {
            pcm.fill('\0');
        } else {
            d->muteUntilMs = 0;
        }
    }
    if (!pcm.isEmpty() && !d->writer.write(pcm)) {
        fail(i18n("Failed to write the audio to disk."));
    }
}

void AudioEngine::emitLevel()
{
    // Peak of the interval, zeroed on every read: that way a short transient
    // never vanishes between two samplings of the meter.
    const float level = perceptual(d->intervalPeak);
    d->intervalPeak = 0.0f;
    Q_EMIT levelChanged(level);
}

void AudioEngine::stop(quint64 runId)
{
    if (runId != d->runId || !d->source) {
        return;
    }

    // Drain what is still in the buffer before closing; without this, the end
    // of the last word is lost.
    onReadyRead();
    teardown();

    const double seconds = d->writer.durationSeconds();
    const QString path = d->writer.path();
    if (!d->writer.finalize()) {
        Q_EMIT captureFailed(runId, i18n("Could not finalize the audio."));
        return;
    }

    qCDebug(SURR_AUDIO) << "capture ended," << seconds << "s";
    Q_EMIT captureFinished(runId, path, seconds);
}

void AudioEngine::abort(quint64 runId)
{
    if (runId != d->runId) {
        return;
    }
    teardown();
    d->writer.discard(); // never leave the user's audio behind
}

void AudioEngine::teardown()
{
    d->levelTimer->stop();
    d->liveFallback->stop();
    if (d->stream) {
        disconnect(d->stream, nullptr, this, nullptr);
        d->stream = nullptr;
    }
    if (d->source) {
        d->source->stop();
        d->source->deleteLater();
        d->source = nullptr;
    }
    d->live = false;
    Q_EMIT levelChanged(0.0f);
}

} // namespace surr
