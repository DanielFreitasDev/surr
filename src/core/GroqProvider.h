#pragma once

#include "CloudProvider.h"

namespace surr {

/**
 * Transcription through Groq: the `CloudProvider` with the `groq` catalog entry.
 *
 * Endpoint and models checked against the official documentation on 2026-12-03:
 * POST https://api.groq.com/openai/v1/audio/transcriptions
 * Models: whisper-large-v3-turbo (fast) and whisper-large-v3 (more accurate).
 */
class GroqProvider : public CloudProvider
{
    Q_OBJECT
public:
    static constexpr const char *kId = "groq";
    static constexpr const char *kModelTurbo = "whisper-large-v3-turbo";
    static constexpr const char *kModelLarge = "whisper-large-v3";

    explicit GroqProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);

    qint64 maxUploadBytes() const override;

    /// The free tier accepts 25 MB; the paid one, 100 MB.
    void setDeveloperTier(bool enabled);

    static QUrl defaultEndpoint();

private:
    bool m_developerTier = false;
};

} // namespace surr
