#pragma once

#include "FileTranscriptionJob.h"

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

class Settings;
class SecretStore;

/// File transcription request, as the command line and the window make it.
/// Empty fields = what is in the surrrc.
struct FileRequest {
    QString input;
    QString provider;   ///< groq, cepify or local
    QString model;      ///< local model (catalog or standalone .gguf)
    QString language;
};

/**
 * Assembles the right service (Groq, own server or local) and the VAD, runs
 * the `FileTranscriptionJob`, applies the custom words and the replacements
 * and writes the record to the history (origin `file`, without keeping a copy
 * of the audio: the original file belongs to the user). Used by the window
 * and by `surr --transcribe`, each in its own process, with its own engine.
 */
class FileTranscriber : public QObject
{
    Q_OBJECT
public:
    FileTranscriber(Settings *settings, SecretStore *secrets, QObject *parent = nullptr);
    ~FileTranscriber() override;

    void start(const FileRequest &request, std::function<void(const FileTranscription &)> done);
    void cancel();
    bool isRunning() const;

    /// Contents of the output file in the requested format (txt, md, srt, vtt).
    static QString render(const FileTranscription &result, const QString &format, const QString &title);
    /// The format from the output file name; "txt" if not recognized.
    static QString formatFromPath(const QString &path);

Q_SIGNALS:
    void progress(const QString &stage, double fraction);

private:
    struct Private;
    Private *d;
};

} // namespace surr
