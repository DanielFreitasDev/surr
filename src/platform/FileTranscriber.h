#pragma once

#include "FileTranscriptionJob.h"

#include <QObject>
#include <QString>

#include <functional>

namespace surr {

class Settings;
class SecretStore;

/// Pedido de transcrição de arquivo, como a linha de comando e a janela o
/// fazem. Campos vazios = o que está no surrrc.
struct FileRequest {
    QString input;
    QString provider;   ///< groq, cepify ou local
    QString model;      ///< modelo local (catálogo ou .gguf avulso)
    QString language;
};

/**
 * Monta o serviço certo (Groq, servidor próprio ou local) e o VAD, roda o
 * `FileTranscriptionJob`, aplica as palavras personalizadas e as
 * substituições e grava o registro no histórico (origem `file`, sem guardar
 * uma cópia do áudio: o arquivo original é do usuário). Usado pela janela e
 * por `surr --transcribe`, cada um no seu processo, com motor próprio.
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

    /// Conteúdo do arquivo de saída no formato pedido (txt, md, srt, vtt).
    static QString render(const FileTranscription &result, const QString &format, const QString &title);
    /// O formato pelo nome do arquivo de saída; "txt" se não reconhecer.
    static QString formatFromPath(const QString &path);

Q_SIGNALS:
    void progress(const QString &stage, double fraction);

private:
    struct Private;
    Private *d;
};

} // namespace surr
