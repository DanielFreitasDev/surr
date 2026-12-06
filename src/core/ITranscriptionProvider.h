#pragma once

#include "TranscriptionResult.h"

#include <QObject>
#include <QString>

namespace surr {

/**
 * Common contract for transcription backends.
 *
 * One transcription at a time, per instance. `transcribe()` is asynchronous:
 * the result arrives through `finished()` or `failed()`, never both.
 */
class ITranscriptionProvider : public QObject
{
    Q_OBJECT
public:
    struct Options {
        QString language;   ///< ISO-639-1 ("pt"); empty = automatic detection.
        QString prompt;     ///< Optional context for the model.
        QString model;
        double temperature = 0.0;
        bool verbose = false; ///< response_format=verbose_json (debug mode).
    };

    using QObject::QObject;
    ~ITranscriptionProvider() override = default;

    /// Stable identifier, used in configuration and in TranscriptionResult.
    virtual QString id() const = 0;
    /// Name shown to the user.
    virtual QString displayName() const = 0;

    /// True when there are enough credentials to attempt a transcription.
    virtual bool isConfigured() const = 0;

    /// Upload limit accepted by the service, in bytes.
    virtual qint64 maxUploadBytes() const = 0;

    /**
     * Sends @p wavPath for transcription.
     * Fails immediately (via `failed()`) if one is already in progress.
     */
    virtual void transcribe(const QString &wavPath, const Options &options) = 0;

    /// Cancels the request in progress, if any. Emits `failed(Cancelled)`.
    virtual void cancel() = 0;

    virtual bool isBusy() const = 0;

Q_SIGNALS:
    void finished(const surr::TranscriptionResult &result);
    void failed(const surr::TranscriptionFailure &failure);
};

} // namespace surr
