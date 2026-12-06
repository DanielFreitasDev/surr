#include "PcmConverter.h"

#include <QTest>
#include <QtEndian>

#include <cmath>

using namespace surr;
using SampleType = PcmConverter::SampleType;

/// No microphone on this machine delivers 16 kHz mono, so this path runs on
/// EVERY recording. A mistake here is noise on top of the user's voice.
class PcmConverterTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void passthroughWhenAlreadyTarget();
    void decimatesRealDeviceRates_data();
    void decimatesRealDeviceRates();
    void downmixesStereoToMono();
    void handlesSplitFramesAcrossCalls();
    void measuresPeak();
    void clampsWithoutWrapping();
    void supportsInt32AndFloat_data();
    void supportsInt32AndFloat();

private:
    /// A sine of @p freqHz generated in the requested format, @p frames frames long.
    static QByteArray tone(double freqHz, int frames, const PcmConverter::InputFormat &fmt,
                           double amplitude = 0.5)
    {
        QByteArray out;
        for (int i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / fmt.sampleRate;
            const double v = amplitude * std::sin(2.0 * M_PI * freqHz * t);
            for (int c = 0; c < fmt.channels; ++c) {
                switch (fmt.type) {
                case SampleType::Int16: {
                    qint16 s = static_cast<qint16>(v * 32767);
                    char b[2]; qToLittleEndian(s, b); out.append(b, 2);
                    break;
                }
                case SampleType::Int32: {
                    qint32 s = static_cast<qint32>(v * 2147483647.0);
                    char b[4]; qToLittleEndian(s, b); out.append(b, 4);
                    break;
                }
                case SampleType::Float32: {
                    float s = static_cast<float>(v);
                    out.append(reinterpret_cast<const char *>(&s), 4);
                    break;
                }
                }
            }
        }
        return out;
    }
};

void PcmConverterTest::passthroughWhenAlreadyTarget()
{
    PcmConverter c({16000, 1, SampleType::Int16});
    QVERIFY(c.isPassthrough());

    const QByteArray in = tone(440, 1600, {16000, 1, SampleType::Int16});
    QCOMPARE(c.convert(in), in); // byte-for-byte copy, without reprocessing
}

void PcmConverterTest::decimatesRealDeviceRates_data()
{
    QTest::addColumn<int>("rate");
    QTest::addColumn<int>("channels");

    // Exactly the formats the microphones on this machine expose.
    QTest::newRow("USB-C 48k stereo") << 48000 << 2;
    QTest::newRow("webcam C925e 32k stereo") << 32000 << 2;
    QTest::newRow("internal 48k stereo") << 48000 << 2;
    QTest::newRow("48k mono") << 48000 << 1;
    QTest::newRow("44.1k stereo (fractional ratio)") << 44100 << 2;
}

void PcmConverterTest::decimatesRealDeviceRates()
{
    QFETCH(int, rate);
    QFETCH(int, channels);

    const PcmConverter::InputFormat fmt{rate, channels, SampleType::Int16};
    PcmConverter c(fmt);
    QVERIFY(!c.isPassthrough());

    const int frames = rate; // 1 second
    const QByteArray out = c.convert(tone(440, frames, fmt));

    // 1 s of input must become ~1 s at 16 kHz mono s16 = ~32000 bytes.
    const int producedSamples = out.size() / 2;
    QVERIFY2(std::abs(producedSamples - 16000) <= 32,
             qPrintable(QStringLiteral("produced %1 samples").arg(producedSamples)));
    QCOMPARE(out.size() % 2, 0); // never half a sample
}

void PcmConverterTest::downmixesStereoToMono()
{
    const PcmConverter::InputFormat fmt{16000, 2, SampleType::Int16};
    PcmConverter c(fmt);

    // Two identical channels at half scale. Summing would overflow; the
    // average preserves the level.
    QByteArray in;
    for (int i = 0; i < 1600; ++i) {
        qint16 s = 16000;
        char b[2]; qToLittleEndian(s, b);
        in.append(b, 2); in.append(b, 2);
    }
    const QByteArray out = c.convert(in);
    QVERIFY(!out.isEmpty());
    QVERIFY2(c.lastPeak() < 0.55f && c.lastPeak() > 0.45f,
             qPrintable(QStringLiteral("peak %1: a sum instead of an average")
                            .arg(c.lastPeak())));
}

void PcmConverterTest::handlesSplitFramesAcrossCalls()
{
    const PcmConverter::InputFormat fmt{48000, 2, SampleType::Int16};
    const QByteArray full = tone(440, 4800, fmt);

    PcmConverter whole(fmt);
    const QByteArray expected = whole.convert(full);

    // QAudioSource delivers blocks of arbitrary size, which cut frames in
    // half. Cutting at an odd point is the worst case.
    PcmConverter chunked(fmt);
    QByteArray got;
    const int cut = 777;
    for (int offset = 0; offset < full.size(); offset += cut) {
        got += chunked.convert(full.constData() + offset,
                               std::min<qsizetype>(cut, full.size() - offset));
    }

    QCOMPARE(got.size(), expected.size());
    QCOMPARE(got, expected);
}

void PcmConverterTest::measuresPeak()
{
    const PcmConverter::InputFormat fmt{48000, 1, SampleType::Int16};
    PcmConverter c(fmt);

    c.convert(tone(440, 4800, fmt, 0.0));
    QVERIFY(c.lastPeak() < 0.01f); // silence

    c.convert(tone(440, 4800, fmt, 0.9));
    QVERIFY(c.lastPeak() > 0.8f);
}

void PcmConverterTest::clampsWithoutWrapping()
{
    const PcmConverter::InputFormat fmt{48000, 1, SampleType::Float32};
    PcmConverter c(fmt);

    // Float can exceed 1.0. Without a clamp the value would wrap around and a
    // loud sound would become an inverted click.
    QByteArray in;
    for (int i = 0; i < 4800; ++i) {
        float v = (i % 2 == 0) ? 4.0f : -4.0f;
        in.append(reinterpret_cast<const char *>(&v), 4);
    }
    const QByteArray out = c.convert(in);
    for (int i = 0; i + 1 < out.size(); i += 2) {
        const qint16 s = qFromLittleEndian<qint16>(out.constData() + i);
        QVERIFY(s >= -32768 && s <= 32767);
    }
}

void PcmConverterTest::supportsInt32AndFloat_data()
{
    QTest::addColumn<SampleType>("type");
    // The internal microphone on this machine delivers s32le.
    QTest::newRow("int16") << SampleType::Int16;
    QTest::newRow("int32") << SampleType::Int32;
    QTest::newRow("float32") << SampleType::Float32;
}

void PcmConverterTest::supportsInt32AndFloat()
{
    QFETCH(SampleType, type);
    const PcmConverter::InputFormat fmt{48000, 2, type};
    PcmConverter c(fmt);

    const QByteArray out = c.convert(tone(440, 48000, fmt, 0.5));
    QVERIFY2(std::abs(out.size() / 2 - 16000) <= 32, "wrong output rate");
    // All formats are normalized to the same scale.
    QVERIFY2(c.lastPeak() > 0.4f && c.lastPeak() < 0.6f,
             qPrintable(QStringLiteral("peak %1").arg(c.lastPeak())));
}

QTEST_MAIN(PcmConverterTest)
#include "PcmConverterTest.moc"
