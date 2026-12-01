#include "DictationStateMachine.h"

#include <QTimer>

#include <limits>

namespace surr {

namespace {
constexpr int kDefaultMinimumHoldMs = 450;
constexpr int kDefaultReleaseDebounceMs = 60;
constexpr int kDefaultHybridTapMs = 300;
constexpr int kDefaultMinSpeechMs = 250;
} // namespace

struct DictationStateMachine::Private {
    State state = State::Idle;
    quint64 runId = 0;

    int minimumHoldMs = kDefaultMinimumHoldMs;
    int releaseDebounceMs = kDefaultReleaseDebounceMs;

    /// Cronômetro da tecla. A duração mínima é medida aqui, e não no áudio:
    /// a captura leva ~140 ms até a primeira amostra, e cobrar isso do
    /// usuário faria 0,55 s de tecla virarem 0,4 s de áudio e serem descartados.
    QElapsedTimer holdTimer;

    /// A tecla foi solta antes de o microfone abrir.
    bool pendingStop = false;
    /// A captura confirmou que amostras chegaram.
    bool captureLive = false;
    /// Encerrando: não iniciar nada novo.
    bool shuttingDown = false;
    /// Texto entregue no ciclo corrente, para relatar em `cycleCompleted`.
    QString deliveredText;

    // --- 0.2 ---
    ShortcutMode mode = ShortcutMode::Hold;
    int hybridTapMs = kDefaultHybridTapMs;
    bool analysisEnabled = false;
    int minSpeechMs = kDefaultMinSpeechMs;
    bool postProcessAlways = false;
    /// O ciclo em curso passa pelo pós-processamento.
    bool postProcess = false;
    /// O ciclo em curso encerra sem tempo mínimo (linha de comando, modo
    /// alternar, gravação travada no modo híbrido).
    bool noMinimum = false;
    /// Modo híbrido: um toque curto travou a gravação até o próximo aperto.
    bool latched = false;
    /// WAV original do ciclo, para seguir com ele se o VAD falhar.
    QString capturedPath;
    /// Texto antes do pós-processamento: é o que se entrega se ele falhar.
    QString textBeforePostProcess;

    QTimer *releaseTimer = nullptr;
};

DictationStateMachine::DictationStateMachine(QObject *parent)
    : QObject(parent), d(new Private)
{
    d->releaseTimer = new QTimer(this);
    d->releaseTimer->setSingleShot(true);
    d->releaseTimer->setInterval(d->releaseDebounceMs);
    connect(d->releaseTimer, &QTimer::timeout, this, [this] { beginStop(); });
}

DictationStateMachine::~DictationStateMachine() { delete d; }

DictationStateMachine::State DictationStateMachine::state() const { return d->state; }
quint64 DictationStateMachine::runId() const { return d->runId; }

void DictationStateMachine::setMinimumHoldMs(int ms) { d->minimumHoldMs = qMax(0, ms); }
int DictationStateMachine::minimumHoldMs() const { return d->minimumHoldMs; }

void DictationStateMachine::setReleaseDebounceMs(int ms)
{
    d->releaseDebounceMs = qMax(0, ms);
    d->releaseTimer->setInterval(d->releaseDebounceMs);
}
int DictationStateMachine::releaseDebounceMs() const { return d->releaseDebounceMs; }

void DictationStateMachine::setShortcutMode(ShortcutMode mode) { d->mode = mode; }
DictationStateMachine::ShortcutMode DictationStateMachine::shortcutMode() const { return d->mode; }
void DictationStateMachine::setHybridTapMs(int ms) { d->hybridTapMs = qMax(0, ms); }
void DictationStateMachine::setAnalysisEnabled(bool enabled) { d->analysisEnabled = enabled; }
bool DictationStateMachine::analysisEnabled() const { return d->analysisEnabled; }
void DictationStateMachine::setMinSpeechMs(int ms) { d->minSpeechMs = qMax(0, ms); }
void DictationStateMachine::setPostProcessAlways(bool always) { d->postProcessAlways = always; }
bool DictationStateMachine::postProcessThisCycle() const { return d->postProcess; }

void DictationStateMachine::setState(State next)
{
    if (d->state == next) {
        return;
    }
    d->state = next;
    Q_EMIT stateChanged(next);
}

void DictationStateMachine::onShortcutPressed()
{
    // Um press que chega dentro da janela de debounce desfaz o release:
    // foi um repique, não um novo ditado.
    if (d->releaseTimer->isActive()) {
        d->releaseTimer->stop();
        return;
    }

    if (d->shuttingDown) {
        return;
    }

    // Alternar, ou gravação travada no híbrido: o segundo aperto encerra.
    if (d->state == State::Recording
        && (d->mode == ShortcutMode::Toggle || (d->mode == ShortcutMode::Hybrid && d->latched))) {
        stopNow();
        return;
    }

    // Fora de Idle o press é ignorado — nunca enfileirado. Enfileirar
    // permitiria duas transcrições concorrentes, que é exatamente o que
    // apertar a tecla de novo durante a transcrição não deve provocar.
    if (d->state != State::Idle) {
        return;
    }

    startCycle(d->postProcessAlways, /*external=*/false);
}

void DictationStateMachine::startCycle(bool postProcess, bool external)
{
    if (d->state != State::Idle || d->shuttingDown) {
        return;
    }
    ++d->runId;
    d->pendingStop = false;
    d->captureLive = false;
    d->latched = false;
    d->noMinimum = external || d->mode == ShortcutMode::Toggle;
    d->postProcess = postProcess || d->postProcessAlways;
    d->holdTimer.start();

    setState(State::Recording);
    Q_EMIT startCaptureRequested(d->runId);
}

void DictationStateMachine::stopNow()
{
    if (d->state != State::Recording) {
        return;
    }
    d->releaseTimer->stop();
    d->noMinimum = true;
    beginStop();
}

void DictationStateMachine::startExternal(bool postProcess)
{
    if (d->releaseTimer->isActive()) {
        d->releaseTimer->stop();
    }
    startCycle(postProcess, /*external=*/true);
}

void DictationStateMachine::stopExternal() { stopNow(); }

void DictationStateMachine::toggleExternal(bool postProcess)
{
    if (d->state == State::Idle) {
        startExternal(postProcess);
    } else if (d->state == State::Recording) {
        stopNow();
    }
}

void DictationStateMachine::onPostProcessShortcutPressed()
{
    if (d->state == State::Idle && !d->shuttingDown && !d->releaseTimer->isActive()) {
        startCycle(/*postProcess=*/true, /*external=*/false);
        return;
    }
    onShortcutPressed();
}

void DictationStateMachine::onPostProcessShortcutReleased() { onShortcutReleased(); }

void DictationStateMachine::onShortcutReleased()
{
    if (d->state != State::Recording) {
        // Release sem gravação correspondente (repique, ou o ciclo já
        // terminou por outro motivo). Ignorar.
        return;
    }
    // Alternar: soltar não faz nada. Gravação já travada: também não.
    if (d->mode == ShortcutMode::Toggle || d->latched || d->noMinimum) {
        return;
    }
    // Híbrido: soltar antes do toque-limite trava a gravação até o próximo
    // aperto; soltar depois encerra como no modo segurar (com o mínimo).
    if (d->mode == ShortcutMode::Hybrid) {
        const qint64 heldMs = d->holdTimer.isValid() ? d->holdTimer.elapsed() : 0;
        if (heldMs < d->hybridTapMs) {
            d->latched = true;
            return;
        }
    }

    if (d->releaseDebounceMs <= 0) {
        beginStop();
        return;
    }
    d->releaseTimer->start();
}

void DictationStateMachine::beginStop()
{
    if (d->state != State::Recording) {
        return;
    }

    // Sem tempo mínimo (linha de comando, alternar, gravação travada): o
    // usuário pediu o fim de forma explícita.
    const qint64 heldMs = d->noMinimum ? std::numeric_limits<qint64>::max()
                                       : (d->holdTimer.isValid() ? d->holdTimer.elapsed() : 0);

    if (!d->captureLive) {
        // A tecla foi solta antes de o dispositivo abrir. Não dá para parar
        // uma captura que ainda não começou; marca-se a intenção e o
        // `onCaptureStarted()` a executa assim que houver o que parar.
        d->pendingStop = true;
        if (heldMs < d->minimumHoldMs) {
            // Curto demais de qualquer forma: aborta sem esperar o áudio.
            Q_EMIT abortCaptureRequested(d->runId);
            finishAbort(AbortReason::TooShort,
                        QStringLiteral("Gravação curta demais — segure a tecla enquanto fala."));
        }
        return;
    }

    if (heldMs < d->minimumHoldMs) {
        Q_EMIT abortCaptureRequested(d->runId);
        finishAbort(AbortReason::TooShort,
                    QStringLiteral("Gravação curta demais — segure a tecla enquanto fala."));
        return;
    }

    setState(State::FinalizingAudio);
    Q_EMIT stopCaptureRequested(d->runId);
}

void DictationStateMachine::onCaptureStarted()
{
    if (d->state != State::Recording) {
        return;
    }
    d->captureLive = true;

    if (d->pendingStop) {
        d->pendingStop = false;
        beginStop();
    }
}

void DictationStateMachine::onCaptureFailed(const QString &message)
{
    if (d->state != State::Recording && d->state != State::FinalizingAudio) {
        return;
    }
    Q_EMIT abortCaptureRequested(d->runId);
    finishAbort(AbortReason::AudioError, message);
}

void DictationStateMachine::onCaptureFinalized(const QString &path, double audioSeconds)
{
    if (d->state != State::FinalizingAudio) {
        return;
    }

    if (path.isEmpty() || audioSeconds <= 0.0) {
        finishAbort(AbortReason::NoAudio,
                    QStringLiteral("Nenhum áudio foi capturado. Verifique o microfone."));
        return;
    }

    if (d->shuttingDown) {
        finishAbort(AbortReason::ShuttingDown, QString());
        return;
    }

    d->capturedPath = path;
    if (d->analysisEnabled) {
        setState(State::Analyzing);
        Q_EMIT analysisRequested(d->runId, path);
        return;
    }

    setState(State::Transcribing);
    Q_EMIT transcriptionRequested(d->runId, path);
}

void DictationStateMachine::onAnalysisFinished(qint64 speechMs, const QString &audioPath)
{
    if (d->state != State::Analyzing) {
        return;
    }
    if (speechMs < d->minSpeechMs) {
        // Sem fala, nada é enviado: economiza cota e evita o texto que o
        // Whisper inventa no silêncio ("Legendas pela comunidade…").
        finishAbort(AbortReason::NoSpeech, QStringLiteral("Não ouvi fala"));
        return;
    }
    setState(State::Transcribing);
    Q_EMIT transcriptionRequested(d->runId, audioPath.isEmpty() ? d->capturedPath : audioPath);
}

void DictationStateMachine::onAnalysisFailed()
{
    if (d->state != State::Analyzing) {
        return;
    }
    // Falha aberta: o VAD quebrado nunca impede um ditado.
    setState(State::Transcribing);
    Q_EMIT transcriptionRequested(d->runId, d->capturedPath);
}

void DictationStateMachine::onTranscriptionRejectedAsNoSpeech()
{
    if (d->state != State::Transcribing) {
        return;
    }
    finishAbort(AbortReason::NoSpeech, QStringLiteral("Não ouvi fala"));
}

void DictationStateMachine::onPostProcessFinished(const QString &text)
{
    if (d->state != State::PostProcessing) {
        return;
    }
    const QString final = text.trimmed().isEmpty() ? d->textBeforePostProcess : text;
    d->deliveredText = final;
    setState(State::Delivering);
    Q_EMIT deliveryRequested(d->runId, final);
}

void DictationStateMachine::onPostProcessFailed(const QString &)
{
    if (d->state != State::PostProcessing) {
        return;
    }
    // O texto transcrito nunca se perde por causa do refinamento.
    d->deliveredText = d->textBeforePostProcess;
    setState(State::Delivering);
    Q_EMIT deliveryRequested(d->runId, d->textBeforePostProcess);
}

void DictationStateMachine::onTranscriptionSucceeded(const QString &text)
{
    if (d->state != State::Transcribing) {
        return;
    }

    if (text.trimmed().isEmpty()) {
        finishAbort(AbortReason::TranscriptionError,
                    QStringLiteral("Nada foi reconhecido no áudio."));
        return;
    }

    if (d->postProcess) {
        d->textBeforePostProcess = text;
        setState(State::PostProcessing);
        Q_EMIT postProcessRequested(d->runId, text);
        return;
    }

    d->deliveredText = text;
    setState(State::Delivering);
    Q_EMIT deliveryRequested(d->runId, text);
}

void DictationStateMachine::onTranscriptionFailed(const QString &message)
{
    if (d->state != State::Transcribing) {
        return;
    }
    finishAbort(AbortReason::TranscriptionError, message);
}

void DictationStateMachine::onDeliveryFinished(bool pasted)
{
    if (d->state != State::Delivering) {
        return;
    }
    const quint64 id = d->runId;
    const QString text = d->deliveredText;
    d->deliveredText.clear();
    d->latched = false;
    d->noMinimum = false;
    d->postProcess = false;
    d->textBeforePostProcess.clear();
    setState(State::Idle);
    Q_EMIT cycleCompleted(id, text, pasted);
}

void DictationStateMachine::onDeliveryFailed(const QString &message)
{
    if (d->state != State::Delivering) {
        return;
    }
    finishAbort(AbortReason::DeliveryError, message);
}

void DictationStateMachine::cancel()
{
    if (d->state == State::Idle) {
        return;
    }
    if (d->state == State::Delivering) {
        // A colagem já está em voo e é curta; deixá-la terminar é mais
        // previsível do que interrompê-la no meio de um Ctrl+V.
        return;
    }
    d->releaseTimer->stop();
    abortStage(AbortReason::Cancelled);
}

void DictationStateMachine::requestShutdown()
{
    d->shuttingDown = true;
    d->releaseTimer->stop();
    if (d->state == State::Idle) {
        return;
    }
    abortStage(AbortReason::ShuttingDown);
}

void DictationStateMachine::abortStage(AbortReason reason)
{
    // O ciclo termina ANTES de a etapa em curso ser cancelada. Quem atende o
    // pedido pode responder na hora, dentro do próprio sinal (o LlmClient
    // chama o callback com "cancelled"; o LocalProvider emite failed): se a
    // máquina ainda estivesse na etapa, essa resposta valeria como falha
    // comum e levaria à entrega do texto que o usuário acabou de cancelar
    // (achado da revisão da 0.2; teste cancelAnsweredSynchronouslyNeverDelivers).
    const State was = d->state;
    const quint64 id = d->runId;
    finishAbort(reason, QString());
    switch (was) {
    case State::Recording:
    case State::FinalizingAudio:
        Q_EMIT abortCaptureRequested(id);
        break;
    case State::Transcribing:
        Q_EMIT transcriptionCancelRequested(id);
        break;
    case State::Analyzing:
        Q_EMIT analysisCancelRequested(id);
        break;
    case State::PostProcessing:
        Q_EMIT postProcessCancelRequested(id);
        break;
    case State::Idle:
    case State::Delivering:
        break;
    }
}

void DictationStateMachine::finishAbort(AbortReason reason, const QString &message)
{
    const quint64 id = d->runId;
    d->pendingStop = false;
    d->captureLive = false;
    d->deliveredText.clear();
    d->latched = false;
    d->noMinimum = false;
    d->postProcess = false;
    d->textBeforePostProcess.clear();
    setState(State::Idle);
    Q_EMIT cycleAborted(id, reason, message);
}

} // namespace surr
