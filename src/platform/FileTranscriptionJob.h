#pragma once

#include "TranscriptionResult.h"

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

class ITranscriptionProvider;
class VadAnalyzer;

/// What a file turned into.
struct FileTranscription {
    bool ok = false;
    QString error;            ///< sentence for the user, when not ok
    QString text;
    QList<TranscriptionSegment> segments;
    qint64 durationMs = 0;
    qint64 elapsedMs = 0;
    QString provider;
    QString model;
};

/**
 * Transcription of a file, end to end (F9): decodes to 16 kHz mono WAV (on
 * disk, bit by bit), measures speech with the VAD, splits at the pauses
 * (target 30 s, cap 40 s) and transcribes piece by piece, adding up the
 * timestamps. The local model receives the whole file: it handles long audio
 * itself and returns the timestamps.
 *
 * Runs in the caller's process (the window or `surr --transcribe`), with its
 * own engine: it never delays the daemon's dictation (F9.3).
 */
class FileTranscriptionJob : public QObject
{
    Q_OBJECT
public:
    FileTranscriptionJob(ITranscriptionProvider *provider, VadAnalyzer *vad, QObject *parent = nullptr);
    ~FileTranscriptionJob() override;

    void setLanguage(const QString &language);
    /// The provider handles long audio on its own (local model).
    void setWholeFile(bool whole);

    void start(const QString &inputFile, std::function<void(const FileTranscription &)> done);
    void cancel();

Q_SIGNALS:
    /// Stage ("Converting audio…", "Transcribing 3 of 12…") and fraction 0–1.
    void progress(const QString &stage, double fraction);

private:
    void finish(FileTranscription result);
    void transcribeNext();

    struct Private;
    Private *d;
};

} // namespace surr
