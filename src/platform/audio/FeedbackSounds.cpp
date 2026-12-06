#include "FeedbackSounds.h"

#include "SurrDebug.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QBuffer>
#include <QMediaDevices>

#include <cmath>
#include <numbers>

namespace surr {

namespace {
struct Note {
    double hz;
    int ms;
};

QList<Note> notesFor(FeedbackSounds::Kind kind)
{
    switch (kind) {
    case FeedbackSounds::Kind::Start:
        return {{660.0, 60}, {990.0, 70}}; // rises: "go ahead"
    case FeedbackSounds::Kind::Stop:
        return {{990.0, 60}, {660.0, 70}}; // falls: "done"
    case FeedbackSounds::Kind::Error:
        return {{330.0, 110}, {0.0, 50}, {330.0, 110}}; // low, twice
    }
    return {};
}
} // namespace

struct FeedbackSounds::Private {
    bool enabled = false;
    double volume = 0.6;
    QString device;
    QAudioSink *sink = nullptr;
    QBuffer *buffer = nullptr;
};

FeedbackSounds::FeedbackSounds(QObject *parent) : QObject(parent), d(new Private) {}

FeedbackSounds::~FeedbackSounds()
{
    if (d->sink) {
        d->sink->stop();
    }
    delete d;
}

void FeedbackSounds::setEnabled(bool enabled) { d->enabled = enabled; }
bool FeedbackSounds::isEnabled() const { return d->enabled; }
void FeedbackSounds::setVolume(double volume) { d->volume = std::clamp(volume, 0.0, 1.0); }
void FeedbackSounds::setOutputDevice(const QString &id) { d->device = id; }

int FeedbackSounds::durationMs(Kind kind)
{
    int ms = 0;
    for (const Note &n : notesFor(kind)) {
        ms += n.ms;
    }
    return ms;
}

int FeedbackSounds::startSoundGuardMs()
{
    // SURR_SOUND_GUARD_MS only for measuring the leak (0 turns the guard off
    // and shows that the sound would enter the recording without it).
    bool ok = false;
    const int forced = qEnvironmentVariableIntValue("SURR_SOUND_GUARD_MS", &ok);
    return ok ? forced : durationMs(Kind::Start) + 250;
}

QByteArray FeedbackSounds::synthesize(Kind kind, double volume)
{
    const double amp = 0.35 * std::clamp(volume, 0.0, 1.0) * 32767.0;
    QByteArray out;
    for (const Note &n : notesFor(kind)) {
        const int count = kSampleRate * n.ms / 1000;
        // 8 ms ramp at the ends: no click at the start and end of the note.
        const int ramp = kSampleRate * 8 / 1000;
        for (int i = 0; i < count; ++i) {
            double env = 1.0;
            if (i < ramp) {
                env = double(i) / ramp;
            } else if (i >= count - ramp) {
                env = double(count - 1 - i) / ramp;
            }
            const double v = n.hz > 0 ? amp * env * std::sin(2.0 * std::numbers::pi * n.hz * i / kSampleRate) : 0.0;
            const qint16 s = qint16(std::lround(v));
            out.append(char(s & 0xff));
            out.append(char((s >> 8) & 0xff));
        }
    }
    return out;
}

void FeedbackSounds::play(Kind kind)
{
    if (!d->enabled || d->volume <= 0.0) {
        return;
    }
    QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (!d->device.isEmpty()) {
        for (const QAudioDevice &o : QMediaDevices::audioOutputs()) {
            if (QString::fromUtf8(o.id()) == d->device) {
                device = o;
            }
        }
    }
    if (device.isNull()) {
        return;
    }
    QAudioFormat format;
    format.setSampleRate(kSampleRate);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    if (d->sink) {
        d->sink->stop();
        d->sink->deleteLater();
        d->buffer->deleteLater();
    }
    d->sink = new QAudioSink(device, format, this);
    d->buffer = new QBuffer(this);
    d->buffer->setData(synthesize(kind, d->volume));
    d->buffer->open(QIODevice::ReadOnly);
    QAudioSink *sink = d->sink;
    connect(sink, &QAudioSink::stateChanged, this, [sink](QAudio::State s) {
        if (s == QAudio::IdleState) {
            sink->stop();
        }
    });
    sink->start(d->buffer);
    qCDebug(SURR_AUDIO) << "sound" << int(kind) << "on" << device.description();
}

} // namespace surr
