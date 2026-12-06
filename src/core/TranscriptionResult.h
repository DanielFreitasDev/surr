#pragma once

#include <QList>
#include <QMetaType>
#include <QString>

#include <chrono>

namespace surr {

/**
 * Normalized result of a transcription.
 *
 * The two providers return JSON in different formats; everything is reduced
 * to this struct so the UI never needs to know which backend answered.
 */
/// Time-stamped segment (local models and files; surr's cloud services do not
/// ask for timestamps in dictation).
struct TranscriptionSegment {
    qint64 startMs = 0;
    qint64 endMs = 0;
    QString text;
};

struct TranscriptionResult {
    QString text;                       ///< Final text, already trimmed.
    QString provider;                   ///< Provider identifier ("groq", "cepify").
    QString model;                      ///< Model actually used.
    std::chrono::milliseconds latency{0}; ///< Time between sending and the response.
    qint64 audioBytes = 0;              ///< Size of the WAV sent.
    QList<TranscriptionSegment> segments; ///< Empty when the service gives no timestamps.
    /// Warning for the user that does not prevent delivery (e.g. "the GPU
    /// failed; transcribed on the CPU"). Never contains the dictated text.
    QString notice;

    bool isEmpty() const { return text.isEmpty(); }
};

/**
 * Failure categories. The UI picks the phrase from the category, and
 * `ProviderErrors` produces the default phrase.
 */
enum class TranscriptionError {
    None,
    NotConfigured,      ///< No API key.
    Authentication,     ///< 401/403.
    RateLimited,        ///< 429.
    PayloadTooLarge,    ///< 413.
    BadRequest,         ///< Other 4xx.
    ServerError,        ///< 5xx.
    Timeout,
    Network,            ///< DNS, connection refused, unreachable proxy.
    ProxyRefused,       ///< The proxy answered and refused the tunnel.
    MalformedResponse,  ///< Invalid JSON or missing the text field.
    EmptyResult,        ///< Empty transcription (silence).
    Cancelled,
};

struct TranscriptionFailure {
    TranscriptionError kind = TranscriptionError::None;
    QString message;    ///< Actionable sentence, ready for the user.
    QString detail;     ///< Technical detail — for the debug log only.
    int httpStatus = 0;
    int retryAfterSeconds = 0; ///< Filled in when kind == RateLimited.
};

} // namespace surr

Q_DECLARE_METATYPE(surr::TranscriptionResult)
Q_DECLARE_METATYPE(surr::TranscriptionFailure)
Q_DECLARE_METATYPE(surr::TranscriptionError)
