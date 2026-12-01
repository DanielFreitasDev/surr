#pragma once

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

/**
 * Converte um arquivo de áudio ou vídeo para WAV de 16 kHz mono, gravando em
 * disco aos poucos: uma hora de áudio nunca vai inteira para a memória (F9.1).
 *
 * Primeiro pelo `QAudioDecoder` (o backend FFmpeg do Qt lê wav, mp3, m4a, ogg,
 * opus, flac e a trilha de áudio de mp4, mkv e webm). Se ele recusar o
 * arquivo, o plano B é o `ffmpeg` em processo à parte, com lista de argumentos
 * (nunca shell) e prazo.
 */
class AudioFileDecoder : public QObject
{
    Q_OBJECT
public:
    explicit AudioFileDecoder(QObject *parent = nullptr);
    ~AudioFileDecoder() override;

    /// Prazo do plano B, por minuto de áudio estimado; padrão generoso.
    static constexpr int kFfmpegTimeoutMs = 30 * 60'000;

    /// @p done(ok, erro técnico, duração em ms, via) — via é "qt" ou "ffmpeg".
    void decode(const QString &input, const QString &wavOutput,
                std::function<void(bool, const QString &, qint64, const QString &)> done);
    void cancel();
    /// Só para os testes: pula o QAudioDecoder e vai direto ao plano B.
    void setForceFfmpeg(bool force);

Q_SIGNALS:
    void progress(qint64 decodedMs, qint64 totalMs);

private:
    void runFfmpeg(const QString &input, const QString &wavOutput, const QString &why);

    struct Private;
    Private *d;
};

} // namespace surr
