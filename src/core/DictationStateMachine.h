#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>

class QTimer;

namespace surr {

/**
 * Máquina de estados do ciclo de ditado.
 *
 * Não conhece áudio, rede nem UI: recebe eventos e emite ordens. Isso a torna
 * testável sem sessão gráfica, que é onde as corridas de apertar/soltar rápido
 * são difíceis de reproduzir à mão.
 *
 *   Idle → Recording → FinalizingAudio → Transcribing → Delivering → Idle
 *
 * Não há estado de erro persistente: toda falha volta a `Idle` e é relatada
 * por `cycleAborted()`. É o que torna o erro recuperável de fato — logo após
 * uma falha a tecla já responde de novo, sem precisar de confirmação.
 *
 * Invariantes que o desenho garante:
 *  - Nunca há duas transcrições em voo: `Activated` fora de `Idle` é ignorado.
 *  - Soltar a tecla encerra no máximo uma gravação, graças ao `runId`.
 *  - Soltar antes de o microfone abrir não perde o evento (`pendingStop`).
 *  - O auto-repeat do teclado não entra aqui: o chamador não escuta o sinal
 *    de repetição do KWin, e um `pressed()` repetido fora de `Idle` é inócuo.
 */
class DictationStateMachine : public QObject
{
    Q_OBJECT
public:
    enum class State {
        Idle,
        Recording,
        FinalizingAudio,
        Transcribing,
        Delivering,
        // 0.2 — sempre no fim. As duas etapas são opcionais: com elas
        // desligadas a máquina nunca passa por aqui.
        Analyzing,      ///< VAD medindo a fala do WAV fechado.
        PostProcessing, ///< LLM refinando o texto.
    };
    Q_ENUM(State)

    /// Como a tecla conduz a gravação (Apêndice F.4 do plano 0.2).
    enum class ShortcutMode {
        Hold,   ///< apertar começa, soltar encerra (o de sempre)
        Toggle, ///< apertar começa, apertar de novo encerra
        Hybrid, ///< toque curto trava a gravação; segurar grava enquanto segura
    };
    Q_ENUM(ShortcutMode)

    /// Motivo pelo qual um ciclo terminou sem entregar texto.
    enum class AbortReason {
        TooShort,       ///< Tecla segurada por menos que o mínimo.
        NoAudio,        ///< Tecla segurada, mas nenhuma amostra chegou.
        AudioError,
        TranscriptionError,
        DeliveryError,
        Cancelled,
        ShuttingDown,
        NoSpeech,       ///< 0.2: o VAD (ou a guarda de texto) não achou fala.
    };
    Q_ENUM(AbortReason)

    explicit DictationStateMachine(QObject *parent = nullptr);
    ~DictationStateMachine() override;

    State state() const;
    bool isBusy() const { return state() != State::Idle; }

    /// Tempo mínimo de tecla segurada para valer um ditado. Padrão 450 ms.
    void setMinimumHoldMs(int ms);
    int minimumHoldMs() const;

    /**
     * Janela em que um `pressed()` cancela um `released()` recém-chegado.
     * Padrão 60 ms. Os testes usam 0 para rodar sem esperar.
     */
    void setReleaseDebounceMs(int ms);
    int releaseDebounceMs() const;

    /// Identificador do ciclo atual; incrementa a cada gravação iniciada.
    quint64 runId() const;

    // --- 0.2 ---
    void setShortcutMode(ShortcutMode mode);
    ShortcutMode shortcutMode() const;
    /// No modo híbrido, soltar antes disto trava a gravação. Padrão 300 ms.
    void setHybridTapMs(int ms);
    /// Liga a etapa de análise (VAD) entre a captura e a transcrição.
    void setAnalysisEnabled(bool enabled);
    bool analysisEnabled() const;
    /// Fala total abaixo disto é "sem fala". Padrão 250 ms.
    void setMinSpeechMs(int ms);
    /// Liga o pós-processamento para todo ciclo ("sempre"). O atalho e a linha
    /// de comando pedem por ciclo, com `startExternal(true)` e afins.
    void setPostProcessAlways(bool always);
    /// O ciclo em curso vai passar pelo pós-processamento?
    bool postProcessThisCycle() const;

public Q_SLOTS:
    // --- Eventos vindos do atalho global ---
    void onShortcutPressed();
    void onShortcutReleased();

    // --- Eventos vindos do gravador ---
    /// O dispositivo abriu e as amostras começaram a chegar.
    void onCaptureStarted();
    void onCaptureFailed(const QString &message);
    /// A gravação foi fechada; @p path é o WAV pronto.
    void onCaptureFinalized(const QString &path, double audioSeconds);

    // --- Eventos vindos da transcrição ---
    void onTranscriptionSucceeded(const QString &text);
    void onTranscriptionFailed(const QString &message);

    // --- Eventos vindos da entrega ---
    void onDeliveryFinished(bool pasted);
    void onDeliveryFailed(const QString &message);

    // --- Eventos externos ---
    void cancel();          ///< Esc, ou o usuário pediu para abortar.
    void requestShutdown(); ///< O aplicativo está encerrando.

    // --- 0.2: análise (VAD) ---
    /// A análise mediu @p speechMs de fala; @p audioPath é o WAV a transcrever
    /// (o recortado, ou vazio para usar o original).
    void onAnalysisFinished(qint64 speechMs, const QString &audioPath);
    /// O VAD falhou: segue com o áudio inteiro (falha aberta).
    void onAnalysisFailed();

    // --- 0.2: texto ---
    /// A guarda de texto concluiu que a transcrição é inventada (eco do
    /// vocabulário, frase-fantasma): o ciclo termina como "sem fala".
    void onTranscriptionRejectedAsNoSpeech();
    void onPostProcessFinished(const QString &text);
    /// O pós-processamento falhou: entrega o texto anterior.
    void onPostProcessFailed(const QString &message);

    // --- 0.2: controle externo (linha de comando, D-Bus, atalhos extras) ---
    /// Começa um ditado, como se a tecla fosse apertada. Sem tempo mínimo.
    void startExternal(bool postProcess);
    /// Encerra o ditado em curso, como se a tecla fosse solta.
    void stopExternal();
    /// Começa se parado; encerra se gravando; senão, nada.
    void toggleExternal(bool postProcess);
    /// O atalho "ditar com pós-processamento" foi apertado ou solto.
    void onPostProcessShortcutPressed();
    void onPostProcessShortcutReleased();

Q_SIGNALS:
    /// Abra o microfone e comece a capturar.
    void startCaptureRequested(quint64 runId);
    /// Feche a captura e finalize o WAV.
    void stopCaptureRequested(quint64 runId);
    /// Descarte a captura sem transcrever (curta demais, cancelada).
    void abortCaptureRequested(quint64 runId);
    /// Envie @p wavPath ao provider selecionado.
    void transcriptionRequested(quint64 runId, const QString &wavPath);
    /// Cancele a requisição em voo.
    void transcriptionCancelRequested(quint64 runId);
    /// Copie e cole @p text.
    void deliveryRequested(quint64 runId, const QString &text);
    // --- 0.2 ---
    /// Rode o VAD em @p wavPath.
    void analysisRequested(quint64 runId, const QString &wavPath);
    void analysisCancelRequested(quint64 runId);
    /// Refine @p text pelo LLM.
    void postProcessRequested(quint64 runId, const QString &text);
    void postProcessCancelRequested(quint64 runId);

    void stateChanged(surr::DictationStateMachine::State state);
    /// Ciclo concluído com sucesso.
    void cycleCompleted(quint64 runId, const QString &text, bool pasted);
    /// Ciclo encerrado sem entregar texto.
    void cycleAborted(quint64 runId, surr::DictationStateMachine::AbortReason reason,
                      const QString &message);

private:
    void setState(State next);
    void beginStop();
    void startCycle(bool postProcess, bool external);
    void stopNow();
    void abortStage(AbortReason reason);
    void finishAbort(AbortReason reason, const QString &message);

    struct Private;
    Private *d;
};

} // namespace surr
