#pragma once

#include "TranscriptionResult.h"

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

class ITranscriptionProvider;
class VadAnalyzer;

/// O que um arquivo virou.
struct FileTranscription {
    bool ok = false;
    QString error;            ///< frase para o usuário, quando não ok
    QString text;
    QList<TranscriptionSegment> segments;
    qint64 durationMs = 0;
    qint64 elapsedMs = 0;
    QString provider;
    QString model;
};

/**
 * Transcrição de um arquivo, de ponta a ponta (F9): decodifica para WAV
 * 16 kHz mono (em disco, aos poucos), mede a fala com o VAD, divide nas pausas
 * (alvo 30 s, teto 40 s) e transcreve pedaço a pedaço, somando as marcas de
 * tempo. O modelo local recebe o arquivo inteiro: ele mesmo lida com áudio
 * longo e devolve as marcas.
 *
 * Roda no processo de quem chama (a janela ou `surr --transcribe`), com motor
 * próprio: nunca atrasa o ditado do daemon (F9.3).
 */
class FileTranscriptionJob : public QObject
{
    Q_OBJECT
public:
    FileTranscriptionJob(ITranscriptionProvider *provider, VadAnalyzer *vad, QObject *parent = nullptr);
    ~FileTranscriptionJob() override;

    void setLanguage(const QString &language);
    /// O provedor dá conta de áudio longo sozinho (modelo local).
    void setWholeFile(bool whole);

    void start(const QString &inputFile, std::function<void(const FileTranscription &)> done);
    void cancel();

Q_SIGNALS:
    /// Etapa ("Convertendo o áudio…", "Transcrevendo 3 de 12…") e fração 0–1.
    void progress(const QString &stage, double fraction);

private:
    void finish(FileTranscription result);
    void transcribeNext();

    struct Private;
    Private *d;
};

} // namespace surr
