#pragma once

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>

#include <functional>

namespace surr {

class EngineClient;

/// Result of the speech analysis of a WAV.
struct VadResult {
    bool ok = false;          ///< false = the VAD failed (and the caller continues with the whole audio)
    QString error;            ///< technical code, for the log only
    qint64 speechMs = 0;
    qint64 durationMs = 0;
    QList<QPair<qint64, qint64>> segments; ///< start and end of each speech segment, in ms
    QString trimmedPath;      ///< WAV trimmed at the ends, if requested and there is speech
};

/// VAD parameters (Appendix F.8 of the 0.2 plan).
struct VadParams {
    double threshold = 0.30;
    int minSpeechMs = 250;
    int minSilenceMs = 100;
    int paddingMs = 300;
    int maxSpeechMs = 0;      ///< 0 = no limit; files use 40 000
};

/**
 * Silence filter (Silero VAD) for any service, local or cloud.
 *
 * It uses its own `surr-engine`, always in CPU mode: the VAD model is 1.2 MB
 * and runs in milliseconds, and someone who only uses Groq should not pay for
 * Vulkan initialization. The engine stays alive between dictations and is shut
 * down after 10 minutes without use.
 *
 * **Fails open:** if the VAD fails (missing engine, error, timeout), the result
 * comes back with `ok = false` and the dictation continues with the whole
 * audio.
 */
class VadAnalyzer : public QObject
{
    Q_OBJECT
public:
    explicit VadAnalyzer(QObject *parent = nullptr);
    ~VadAnalyzer() override;

    void setEnginePath(const QString &path);
    void setModelPath(const QString &path);
    void setTimeoutMs(int ms);

    /// Analyzes @p wavPath; with a non-empty @p trimTo, writes the trimmed audio there.
    void analyze(const QString &wavPath, const VadParams &params, const QString &trimTo,
                 std::function<void(const VadResult &)> done);
    void cancel();
    /// Shuts down the VAD engine.
    void stop();

private:
    struct Private;
    Private *d;
};

} // namespace surr
