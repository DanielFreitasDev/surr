#include "AudioFileDecoder.h"

#include "PcmConverter.h"
#include "SurrDebug.h"
#include "WavWriter.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QFile>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <memory>

namespace surr {

struct AudioFileDecoder::Private {
    QAudioDecoder *decoder = nullptr;
    QProcess *ffmpeg = nullptr;
    WavWriter writer;
    std::unique_ptr<PcmConverter> converter;
    QString input;
    QString output;
    qint64 totalMs = 0;
    bool forceFfmpeg = false;
    bool finished = false;
    std::function<void(bool, const QString &, qint64, const QString &)> done;
};

AudioFileDecoder::AudioFileDecoder(QObject *parent) : QObject(parent), d(new Private) {}

AudioFileDecoder::~AudioFileDecoder()
{
    if (d->ffmpeg) {
        d->ffmpeg->disconnect(this);
        d->ffmpeg->kill();
    }
    delete d;
}

void AudioFileDecoder::setForceFfmpeg(bool force) { d->forceFfmpeg = force; }

void AudioFileDecoder::decode(const QString &input, const QString &wavOutput,
                              std::function<void(bool, const QString &, qint64, const QString &)> done)
{
    d->input = input;
    d->output = wavOutput;
    d->done = std::move(done);
    d->finished = false;
    d->totalMs = 0;
    d->converter.reset();

    auto finish = [this](bool ok, const QString &err, const QString &via) {
        if (d->finished) {
            return;
        }
        d->finished = true;
        const qint64 ms = qint64(d->writer.durationSeconds() * 1000);
        if (ok) {
            ok = d->writer.finalize();
        } else {
            d->writer.discard();
        }
        auto cb = std::move(d->done);
        if (cb) {
            cb(ok, err, ms, via);
        }
    };

    if (!QFile::exists(input)) {
        finish(false, QStringLiteral("file not found"), QString());
        return;
    }
    if (d->forceFfmpeg) {
        runFfmpeg(input, wavOutput, QStringLiteral("forced"));
        return;
    }
    if (!d->writer.open(wavOutput, WavWriter::Format{})) {
        finish(false, d->writer.errorString(), QString());
        return;
    }

    delete d->decoder;
    d->decoder = new QAudioDecoder(this);
    // Asks for 16 kHz mono 16 bits; Qt's backend resamples. If it delivers
    // another format anyway, the dictation's PcmConverter converts it.
    QAudioFormat fmt;
    fmt.setSampleRate(16000);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);
    d->decoder->setAudioFormat(fmt);
    d->decoder->setSource(QUrl::fromLocalFile(input));

    connect(d->decoder, &QAudioDecoder::durationChanged, this, [this](qint64 ms) { d->totalMs = ms; });
    connect(d->decoder, &QAudioDecoder::bufferReady, this, [this] {
        const QAudioBuffer buf = d->decoder->read();
        if (!buf.isValid()) {
            return;
        }
        const QAudioFormat f = buf.format();
        if (f.sampleRate() == 16000 && f.channelCount() == 1 && f.sampleFormat() == QAudioFormat::Int16) {
            d->writer.write(buf.constData<char>(), buf.byteCount());
        } else {
            if (!d->converter) {
                PcmConverter::InputFormat in;
                in.sampleRate = f.sampleRate();
                in.channels = f.channelCount();
                in.type = f.sampleFormat() == QAudioFormat::Float ? PcmConverter::SampleType::Float32
                    : f.sampleFormat() == QAudioFormat::Int32           ? PcmConverter::SampleType::Int32
                                                                        : PcmConverter::SampleType::Int16;
                d->converter = std::make_unique<PcmConverter>(in);
            }
            d->writer.write(d->converter->convert(buf.constData<char>(), buf.byteCount()));
        }
        Q_EMIT progress(qint64(d->writer.durationSeconds() * 1000), d->totalMs);
    });
    connect(d->decoder, &QAudioDecoder::finished, this, [this, finish] {
        if (d->writer.bytesWritten() == 0) {
            // Finished with no audio at all (a video with no track, or a format
            // the backend accepted but did not decode): try ffmpeg.
            d->writer.discard();
            runFfmpeg(d->input, d->output, QStringLiteral("Qt delivered no audio"));
            return;
        }
        finish(true, QString(), QStringLiteral("qt"));
    });
    connect(d->decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error), this,
            [this](QAudioDecoder::Error) {
                const QString why = d->decoder->errorString();
                qCInfo(SURR_AUDIO) << "QAudioDecoder refused the file (" << why << "); trying ffmpeg";
                d->decoder->stop();
                d->writer.discard();
                runFfmpeg(d->input, d->output, why);
            });
    d->decoder->start();
}

void AudioFileDecoder::runFfmpeg(const QString &input, const QString &wavOutput, const QString &why)
{
    // From here on ffmpeg decides: QAudioDecoder sometimes reports an error
    // and then "finished" for the same file, and both triggered plan B; the
    // second one killed the first process still running (measured with an
    // .mp3 that is not audio).
    if (d->decoder) {
        d->decoder->disconnect(this);
        d->decoder->stop();
    }
    if (d->ffmpeg && d->ffmpeg->state() != QProcess::NotRunning) {
        return;
    }
    auto fail = [this](const QString &err) {
        if (d->finished) {
            return;
        }
        d->finished = true;
        QFile::remove(d->output);
        auto cb = std::move(d->done);
        if (cb) {
            cb(false, err, 0, QStringLiteral("ffmpeg"));
        }
    };
    const QString exe = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (exe.isEmpty()) {
        fail(QStringLiteral("unsupported format (%1) and ffmpeg is missing").arg(why));
        return;
    }
    delete d->ffmpeg;
    d->ffmpeg = new QProcess(this);
    d->ffmpeg->setProgram(exe);
    // Argument list, never a shell: the file name is data, not a command.
    d->ffmpeg->setArguments({QStringLiteral("-nostdin"), QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"),
                             QStringLiteral("error"), QStringLiteral("-y"), QStringLiteral("-i"), input,
                             QStringLiteral("-vn"), QStringLiteral("-ac"), QStringLiteral("1"), QStringLiteral("-ar"),
                             QStringLiteral("16000"), QStringLiteral("-sample_fmt"), QStringLiteral("s16"),
                             QStringLiteral("-f"), QStringLiteral("wav"), wavOutput});
    auto *timer = new QTimer(d->ffmpeg);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, d->ffmpeg, [this, fail] {
        d->ffmpeg->kill();
        fail(QStringLiteral("ffmpeg exceeded the deadline"));
    });
    connect(d->ffmpeg, &QProcess::errorOccurred, this, [fail](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            fail(QStringLiteral("ffmpeg could not be started"));
        }
    });
    connect(d->ffmpeg, &QProcess::finished, this, [this, timer, fail, wavOutput](int code, QProcess::ExitStatus st) {
        timer->stop();
        if (d->finished) {
            return;
        }
        if (st != QProcess::NormalExit || code != 0) {
            fail(QStringLiteral("ffmpeg failed (code %1)").arg(code));
            return;
        }
        d->finished = true;
        QFile::setPermissions(wavOutput, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        const qint64 size = QFile(wavOutput).size();
        auto cb = std::move(d->done);
        if (cb) {
            cb(size > 44, size > 44 ? QString() : QStringLiteral("no audio"), size > 44 ? (size - 44) / 32 : 0,
               QStringLiteral("ffmpeg"));
        }
    });
    timer->start(kFfmpegTimeoutMs);
    d->ffmpeg->start();
}

void AudioFileDecoder::cancel()
{
    if (d->decoder) {
        d->decoder->stop();
    }
    if (d->ffmpeg && d->ffmpeg->state() != QProcess::NotRunning) {
        d->ffmpeg->kill();
    }
    if (!d->finished) {
        d->finished = true;
        d->writer.discard();
        QFile::remove(d->output);
        auto cb = std::move(d->done);
        if (cb) {
            cb(false, QStringLiteral("canceled"), 0, QString());
        }
    }
}

} // namespace surr
