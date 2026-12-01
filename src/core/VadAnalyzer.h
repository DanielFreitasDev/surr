#pragma once

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>

#include <functional>

namespace surr {

class EngineClient;

/// Resultado da análise de fala de um WAV.
struct VadResult {
    bool ok = false;          ///< falso = o VAD falhou (e o chamador segue com o áudio inteiro)
    QString error;            ///< código técnico, só para log
    qint64 speechMs = 0;
    qint64 durationMs = 0;
    QList<QPair<qint64, qint64>> segments; ///< início e fim de cada trecho de fala, em ms
    QString trimmedPath;      ///< WAV recortado nas pontas, se pedido e houver fala
};

/// Parâmetros do VAD (Apêndice F.8 do plano 0.2).
struct VadParams {
    double threshold = 0.30;
    int minSpeechMs = 250;
    int minSilenceMs = 100;
    int paddingMs = 300;
    int maxSpeechMs = 0;      ///< 0 = sem limite; arquivos usam 40 000
};

/**
 * Filtro de silêncio (Silero VAD) para qualquer serviço, local ou de nuvem.
 *
 * Usa um `surr-engine` próprio, sempre em modo CPU: o modelo do VAD tem 1,2 MB
 * e roda em milissegundos, e quem usa só a Groq não deve pagar a inicialização
 * do Vulkan. O motor fica vivo entre ditados e é encerrado depois de 10 minutos
 * sem uso.
 *
 * **Falha aberta:** se o VAD falhar (motor ausente, erro, prazo), o resultado
 * volta com `ok = false` e o ditado segue com o áudio inteiro.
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

    /// Analisa @p wavPath; com @p trimTo não vazio, grava ali o recorte.
    void analyze(const QString &wavPath, const VadParams &params, const QString &trimTo,
                 std::function<void(const VadResult &)> done);
    void cancel();
    /// Encerra o motor do VAD.
    void stop();

private:
    struct Private;
    Private *d;
};

} // namespace surr
