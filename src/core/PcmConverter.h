#pragma once

#include <QByteArray>
#include <vector>

namespace surr {

/**
 * Converts the PCM the device delivers into what the STT wants:
 * mono, signed 16-bit, 16 kHz.
 *
 * It exists because no microphone on this machine offers the target natively —
 * they are 48 kHz or 32 kHz, always stereo. Since both are integer multiples
 * of 16 kHz, the conversion is integer decimation after a low-pass filter; the
 * arbitrary-ratio path exists for hardware we have not seen.
 *
 * It works as a stream: it keeps the filter state and the phase between
 * calls, so consecutive blocks do not produce a click at the seams.
 */
class PcmConverter
{
public:
    enum class SampleType { Int16, Int32, Float32 };

    struct InputFormat {
        int sampleRate = 48000;
        int channels = 2;
        SampleType type = SampleType::Int16;

        bool isValid() const;
        int bytesPerSample() const;
        int bytesPerFrame() const { return channels * bytesPerSample(); }
    };

    static constexpr int kTargetRate = 16000;

    explicit PcmConverter(const InputFormat &format);

    /// True when the input already is the target and the conversion is a direct copy.
    bool isPassthrough() const;

    /**
     * Converts @p input and returns mono s16 PCM at 16 kHz.
     * Incomplete bytes of a frame are kept for the next call.
     */
    QByteArray convert(const char *data, qint64 size);
    QByteArray convert(const QByteArray &input)
    {
        return convert(input.constData(), input.size());
    }

    /// Absolute peak (0..1) of the last converted block.
    float lastPeak() const { return m_lastPeak; }

    void reset();

private:
    /// Reads a frame and returns the average of the channels, normalized to -1..1.
    float readFrameMono(const char *frame) const;

    InputFormat m_format;
    bool m_passthrough = false;

    // Decimation ratio: an integer when the rate is a multiple of 16 kHz.
    int m_decimation = 1;
    double m_ratio = 1.0;
    double m_phase = 0.0;

    // 2-pole low-pass before decimating. Without it, everything above 8 kHz
    // folds back as noise in the voice band.
    double m_lp1 = 0.0;
    double m_lp2 = 0.0;
    double m_alpha = 1.0;

    QByteArray m_partial;   ///< incomplete frame between calls
    float m_lastPeak = 0.0f;
    float m_pendingSample = 0.0f;
    bool m_hasPending = false;
};

} // namespace surr
