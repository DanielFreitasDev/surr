#include "ApplicationController.h"

#include "AudioRecorder.h"
#include "CloudProvider.h"
#include "ClipboardManager.h"
#include "DeliveryCoordinator.h"
#include "DictationStateMachine.h"
#include "EisInjector.h"
#include "EnginePaths.h"
#include "LlmModelInstaller.h"
#include "LocalProvider.h"
#include "ModelCatalog.h"
#include "ModelDownloader.h"
#include "ModelStore.h"
#include "VadAnalyzer.h"
#include "ControlClient.h"
#include "GlobalShortcutManager.h"
#include "HistoryStore.h"
#include "OverlayController.h"
#include "ProxyResolver.h"
#include "RemoteDesktopSession.h"
#include "SecretStore.h"
#include "InterfaceLanguage.h"
#include "Settings.h"
#include "SurrDebug.h"
#include "TextReplacer.h"
#include "TextPipeline.h"
#include "CustomWords.h"
#include "UserHook.h"
#include "PostProcessor.h"
#include "Services.h"
#include "PromptLibrary.h"
#include "TrayIcon.h"
#include "UpdateManager.h"
#include "FeedbackSounds.h"
#include "surr_config.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>

namespace surr {

namespace {
/// Atraso antes de aquecer a sessão do portal. O diálogo de autorização
/// rouba foco; pedir isso no meio de um ditado faria o Ctrl+V chegar na
/// janela errada. Pedir logo depois da partida deixa o caminho livre.
constexpr int kPortalWarmupMs = 1500;
/// Teto de reconexões do EIS antes de desistir e ficar só na cópia.
constexpr int kMaxEisRetries = 3;
} // namespace

struct ApplicationController::Private {
    Options options;
    Settings *settings = nullptr;
    SecretStore *secrets = nullptr;
    QNetworkAccessManager *nam = nullptr;

    DictationStateMachine *machine = nullptr;
    GlobalShortcutManager *shortcuts = nullptr;
    AudioRecorder *recorder = nullptr;
    OverlayController *overlay = nullptr;
    TrayIcon *tray = nullptr;
    FeedbackSounds *sounds = nullptr;

    RemoteDesktopSession *session = nullptr;
    ClipboardManager *clipboard = nullptr;
    EisInjector *injector = nullptr;
    DeliveryCoordinator *delivery = nullptr;

    /// Um cliente só para a nuvem: o provedor do catálogo que estiver
    /// escolhido, reconfigurado a cada recarga (nunca no meio de um pedido).
    CloudProvider *cloud = nullptr;
    LocalProvider *local = nullptr;
    ITranscriptionProvider *active = nullptr;

    // 0.2
    VadAnalyzer *vad = nullptr;
    ModelStore *models = nullptr;
    ModelDownloader *downloader = nullptr;
    LlmModelInstaller *llmInstaller = nullptr;
    /// Do ciclo em curso: a fala medida pelo VAD (−1 = não medida) e o
    /// recorte gerado, que é apagado no fim do ciclo.
    qint64 speechMs = -1;
    QString trimmedPath;
    /// Aviso que acompanha a entrega (ex.: "a GPU falhou; transcrito na CPU").
    QString notice;
    /// Última transcrição entregue, para "Copiar última transcrição" quando o
    /// histórico está desligado. Só em memória.
    QString lastText;
    /// "Copiar última transcrição" em curso: a entrega é só cópia, e a
    /// colagem automática volta ao que estava quando ela termina.
    bool copyingLast = false;

    HistoryStore *history = nullptr;
    UserHook *hook = nullptr;
    PostProcessor *post = nullptr;
    QTimer *retention = nullptr;
    /// Do ciclo em curso, para o registro do histórico. Nunca vai ao log.
    struct Cycle {
        QString rawText;
        QString provider;
        QString model;
        qint64 latencyMs = 0;
        QString error;
        bool recorded = false;
        bool postProcessed = false;
        QString promptName;
        QString llmProvider;
        QString llmModel;
    } cycle;

    bool shuttingDown = false;
    int eisRetries = 0;

    // 0.9: atualização. O daemon de teste (--instance) não tem: nunca sai para
    // a rede nem mostra aviso na área de trabalho de ninguém.
    UpdateManager *updates = nullptr;
    /// start() terminou: é o "ready" do health(), que o supervisor exige.
    bool ready = false;
    /// O atalho no portal: pending, bound, failed ou off (sem portal).
    QString shortcutState = QStringLiteral("pending");
    /// O supervisor pediu para sair: sai no fim do ditado em curso.
    bool quitWhenIdle = false;
    // O vigia do portal avisa igual quando o serviço estreia e quando ele
    // reinicia; sem esta marca não dá para separar os dois casos.
    bool portalSeen = false;
};

ApplicationController::ApplicationController(QObject *parent) : QObject(parent), d(new Private) {}

ApplicationController::ApplicationController(const Options &options, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->options = options;
}

namespace {
QString stateName(DictationStateMachine::State s)
{
    using S = DictationStateMachine::State;
    switch (s) {
    case S::Idle:
        return QStringLiteral("idle");
    case S::Recording:
        return QStringLiteral("recording");
    case S::FinalizingAudio:
        return QStringLiteral("finalizing");
    case S::Analyzing:
        return QStringLiteral("analyzing");
    case S::Transcribing:
        return QStringLiteral("transcribing");
    case S::PostProcessing:
        return QStringLiteral("refining");
    case S::Delivering:
        return QStringLiteral("delivering");
    }
    return QStringLiteral("idle");
}
} // namespace

ApplicationController::~ApplicationController() { delete d; }

bool ApplicationController::start()
{
    // O proxy precisa entrar antes de qualquer requisição: numa rede que o
    // exige, o autostart não herda as variáveis do shell.
    ProxyResolver::applyToApplication();

    d->settings = new Settings(this);
    d->secrets = new SecretStore(this);
    d->nam = new QNetworkAccessManager(this);

    d->machine = new DictationStateMachine(this);
    // Sem debounce: o auto-repeat não chega pelo portal (medido), e 60 ms de
    // atraso no encerramento não compram nada aqui.
    d->machine->setReleaseDebounceMs(0);

    d->recorder = new AudioRecorder(this);

    d->overlay = new OverlayController(this);
    d->sounds = new FeedbackSounds(this);
    if (!d->overlay->initialize()) {
        qCWarning(SURR_UI) << "a cápsula não pôde ser criada; seguindo sem ela";
    }

    // A instância de teste não aparece na bandeja do usuário.
    d->tray = new TrayIcon(this, d->options.instance.isEmpty());
    if (d->options.instance.isEmpty()) {
        d->updates = new UpdateManager(d->settings, d->tray, d->nam, this);
        connect(d->updates, &UpdateManager::statusChanged, this, &ApplicationController::updateStatusChanged);
    }

    d->cloud = new CloudProvider(TranscriptionProfiles::get(QStringLiteral("groq")), d->nam, this);
    d->local = new LocalProvider(this);
    d->local->setEnginePath(EnginePaths::engine());

    d->vad = new VadAnalyzer(this);
    d->vad->setEnginePath(EnginePaths::engine());
    d->vad->setModelPath(EnginePaths::vadModel());

    d->models = new ModelStore(ModelCatalog::builtin(), ModelStore::defaultDirectory(), this);
    d->downloader = new ModelDownloader(d->nam, this);
    d->downloader->setAllowedHosts(d->models->catalog().allowedHosts());
    d->models->refresh();
    // 0.6: o modelo de pós-processamento do surr vai para o Ollama. Um
    // downloader próprio, para ele nunca entrar no ModelStore dos modelos de
    // voz; o arquivo fica no cache só até o Ollama guardar a cópia dele.
    d->llmInstaller = new LlmModelInstaller(d->nam, this);
    d->llmInstaller->setAllowedHosts(d->models->catalog().allowedHosts());
    d->llmInstaller->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
                                       + QStringLiteral("/surr/llm"));

    // 0.9: uma atualização que parou no meio deixa uma marca. Ela se resolve
    // antes de abrir o histórico, que pode precisar voltar à cópia de antes da
    // troca (a versão nova o migrou, e esta o abriria só para leitura).
    if (d->options.instance.isEmpty()) {
        const QString pending = UpdateManager::resolvePendingUpdate();
        if (!pending.isEmpty()) {
            d->tray->notify(QStringLiteral("Surr"), pending, false);
        }
    }

    // Histórico: um erro aqui nunca derruba o ditado — sem banco, o ciclo
    // segue igual ao da 0.1.0 (áudio apagado depois do envio).
    d->hook = new UserHook(this);
    d->post = new PostProcessor(d->nam, this);
    d->history = new HistoryStore(this);
    if (!d->history->open()) {
        qCWarning(SURR_APP) << "histórico indisponível; os ditados seguem sem registro";
    }
    // Limpeza fora do ditado: 1 min depois da partida e a cada 6 h; se um
    // ciclo estiver em curso, fica para a próxima.
    auto runRetention = [this] {
        if (!d->machine->isBusy() && d->history->isOpen()) {
            d->history->applyRetention(QDateTime::currentDateTimeUtc(), d->settings->historyTextRetentionDays(),
                                       d->settings->historyAudioRetentionDays(),
                                       qint64(d->settings->historyAudioMaxMb()) * 1024 * 1024);
        }
    };
    d->retention = new QTimer(this);
    d->retention->setInterval(6 * 60 * 60 * 1000);
    connect(d->retention, &QTimer::timeout, this, runRetention);
    d->retention->start();
    QTimer::singleShot(60'000, this, runRetention);

    d->session = new RemoteDesktopSession(this);
    d->clipboard = new ClipboardManager(this);
    d->injector = new EisInjector(this);
    d->delivery = new DeliveryCoordinator(d->clipboard, d->injector, this);

    // Todas as peças que guardam cópia de configuração já existem: um ponto
    // só para alimentá-las, o mesmo que o reloadSettings usa depois.
    applyLiveSettings();

    // ---- Credenciais -------------------------------------------------
    connect(d->secrets, &SecretStore::readyChanged, this, [this](bool) {
        // Importa a chave que o aplicativo anterior deixou em texto puro.
        if (!d->secrets->has(QLatin1String(SecretStore::kGroqKey))
            && !SecretStore::groqKeyComesFromEnvironment()) {
            const QString legacy = SecretStore::findLegacyGroqKey();
            if (!legacy.isEmpty()
                && d->secrets->write(QLatin1String(SecretStore::kGroqKey), legacy)) {
                qCInfo(SURR_APP) << "chave da Groq importada para o KWallet";
            }
        }
        applySecrets();
        selectActiveProvider();

        d->session->setRestoreToken(d->secrets->read(QLatin1String(SecretStore::kRestoreToken)));
        // Só aquece a sessão se já houver autorização guardada; sem token,
        // abrir o diálogo sozinho na partida roubaria foco sem o usuário pedir.
        if (d->options.noPortal) {
            return;
        }
        QTimer::singleShot(kPortalWarmupMs, this, [this] {
            if (!d->secrets->read(QLatin1String(SecretStore::kRestoreToken)).isEmpty()) {
                d->session->open(QString(), /*interactive=*/false);
            } else {
                d->tray->setPasteAuthorized(false);
            }
        });
    });
    d->secrets->open();

    // ---- Atalho global ------------------------------------------------
    d->shortcuts = new GlobalShortcutManager(this);
    d->shortcuts->setPreferredTrigger(d->settings->preferredTrigger());
    connect(d->shortcuts, &GlobalShortcutManager::pressed, d->machine,
            &DictationStateMachine::onShortcutPressed);
    connect(d->shortcuts, &GlobalShortcutManager::released, d->machine,
            &DictationStateMachine::onShortcutReleased);
    connect(d->shortcuts, &GlobalShortcutManager::triggerDescriptionChanged, this,
            [this](const QString &t) { d->tray->setTriggerDescription(t); });
    connect(d->shortcuts, &GlobalShortcutManager::boundChanged, this, [this](bool bound) {
        if (d->shortcutState != QLatin1String("failed") || bound) {
            d->shortcutState = bound ? QStringLiteral("bound") : QStringLiteral("pending");
        }
    });
    connect(d->shortcuts, &GlobalShortcutManager::unavailable, this, [this](const QString &why) {
        d->shortcutState = QStringLiteral("failed");
        qCWarning(SURR_SHORTCUT) << why;
        d->tray->setStatus(TrayIcon::Status::Error, QStringLiteral("Atalho indisponível"));
        d->tray->notify(QStringLiteral("Atalho global indisponível"), why, true);
    });
    connect(d->shortcuts, &GlobalShortcutManager::postProcessPressed, d->machine,
            &DictationStateMachine::onPostProcessShortcutPressed);
    connect(d->shortcuts, &GlobalShortcutManager::postProcessReleased, d->machine,
            &DictationStateMachine::onPostProcessShortcutReleased);
    connect(d->shortcuts, &GlobalShortcutManager::cancelPressed, this,
            &ApplicationController::cancelDictation);
    // Os atalhos opcionais entram na lista antes do primeiro bind: com eles
    // desligados (o padrão), a lista é a da 0.1.0 e nenhum diálogo abre.
    d->shortcuts->setOptionalShortcuts(d->settings->postProcessShortcutEnabled(),
                                       d->settings->cancelShortcutEnabled());
    if (!d->options.noPortal) {
        d->shortcuts->bind();
    } else {
        d->shortcutState = QStringLiteral("off");
    }

    // ---- Sessão do portal / entrega ------------------------------------
    connect(d->session, &RemoteDesktopSession::restoreTokenChanged, this,
            [this](const QString &token) {
                // Uso único: gravar o novo é o que mantém a permissão viva.
                d->secrets->write(QLatin1String(SecretStore::kRestoreToken), token);
            });
    connect(d->session, &RemoteDesktopSession::ready, this, [this](int eisFd) {
        d->clipboard->setSession(d->session->sessionHandle());
        // Sobreviveu 60 s: considera-se estável e o contador volta a zero.
        QTimer::singleShot(60'000, this, [this] { d->eisRetries = 0; });
        if (!d->injector->attach(eisFd)) {
            qCWarning(SURR_INJECT) << "não foi possível anexar o EIS";
        }
        d->tray->setPasteAuthorized(true);
    });
    connect(d->session, &RemoteDesktopSession::failed, this,
            [this](const QString &message, bool) {
                qCInfo(SURR_PORTAL) << "sessão de colagem indisponível:" << message;
                d->tray->setPasteAuthorized(false);
            });
    connect(d->session, &RemoteDesktopSession::closed, this, [this] {
        d->clipboard->clearSession();
        d->injector->detach();
        d->tray->setPasteAuthorized(false);
    });
    connect(d->injector, &EisInjector::disconnected, this, [this] {
        // O descritor não é reaproveitável: a sessão inteira precisa ser
        // refeita. Com espera crescente e teto de tentativas — sem isso,
        // uma recusa persistente do compositor vira laço de reconexão a
        // cada segundo, que foi o que aconteceu na primeira versão.
        d->clipboard->clearSession();
        // Fechar AQUI, e não junto da reabertura: assim este caminho nunca
        // derruba uma sessão que o vigia do portal já tenha refeito enquanto
        // a espera corria. Com o `close()` lá embaixo, um reinício do portal
        // acionava os dois caminhos e eles se atropelavam — cada derrubada
        // alimentava a próxima tentativa, e em 14 s deu quatro sessões e uma
        // notificação falsa de "colagem indisponível".
        d->session->close();
        if (d->eisRetries >= kMaxEisRetries) {
            qCWarning(SURR_INJECT)
                << "EIS caiu" << d->eisRetries << "vezes; desistindo da colagem automática";
            d->tray->setPasteAuthorized(false);
            d->tray->notify(QStringLiteral("Surr"),
                            QStringLiteral("A colagem automática ficou indisponível. "
                                           "O texto continua indo para a área de transferência."),
                            true);
            return;
        }
        const int delayMs = 2000 * (1 << d->eisRetries); // 2 s, 4 s, 8 s
        ++d->eisRetries;
        QTimer::singleShot(delayMs, this, [this] {
            if (d->shuttingDown || d->machine->state() != DictationStateMachine::State::Idle) {
                return;
            }
            // Sem `close()`: se outro caminho já refez a sessão, a guarda do
            // open() reconhece e este pedido vira o silêncio que deve ser.
            d->session->open(QString(), false);
        });
    });

    // O portal pode reiniciar; a sessão morre junto e precisa ser refeita.
    //
    // Cuidado: WatchForOwnerChange também dispara quando o serviço aparece
    // pela PRIMEIRA vez, e no boot é isso que acontece — o autostart sobe o
    // surr antes do xdg-desktop-portal (medido em 2026-08-31: surr pid 3027,
    // portal pid 3052, no mesmo segundo). Tomar a estreia por reinício refazia
    // as sessões por cima das que estavam nascendo. O que separa os dois casos
    // é já ter visto o portal com dono alguma vez.
    auto *watcher = new QDBusServiceWatcher(QStringLiteral("org.freedesktop.portal.Desktop"),
                                            QDBusConnection::sessionBus(),
                                            QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &oldOwner, const QString &newOwner) {
                if (d->shuttingDown || d->options.noPortal) {
                    return;
                }
                if (newOwner.isEmpty()) {
                    // Caiu: da próxima vez que voltar é reinício de verdade.
                    d->portalSeen = true;
                    return;
                }
                const bool firstAppearance = !d->portalSeen && oldOwner.isEmpty();
                d->portalSeen = true;
                if (firstAppearance) {
                    return;
                }
                qCInfo(SURR_PORTAL) << "o portal reiniciou; refazendo as sessões";
                d->injector->detach();
                d->clipboard->clearSession();
                // Fechar antes de reabrir: a sessão morreu junto com o portal,
                // mas deste lado `active` seguiria true e o open() lá embaixo
                // desistiria em silêncio.
                d->session->close();
                d->shortcuts->bind();
                QTimer::singleShot(kPortalWarmupMs, this,
                                   [this] { d->session->open(QString(), false); });
            });

    // ---- Máquina de estados -------------------------------------------
    connect(d->machine, &DictationStateMachine::startCaptureRequested, this, [this](quint64 id) {
        d->cycle = Private::Cycle();
        d->speechMs = -1;
        d->trimmedPath.clear();
        d->notice.clear();
        d->overlay->beginRecording();
        d->tray->setStatus(TrayIcon::Status::Recording);
        d->recorder->start(id);
        if (d->sounds->isEnabled()) {
            d->sounds->play(FeedbackSounds::Kind::Start);
            // O som sai na caixa e volta pelo microfone: o que chegar até ele
            // acabar (mais as latências de saída e de captura) vira silêncio.
            d->recorder->muteUntil(QDateTime::currentMSecsSinceEpoch() + FeedbackSounds::startSoundGuardMs());
        }
        // Pré-carga: o modelo local carrega enquanto o usuário fala. Quando a
        // tecla é solta ele já está pronto (Turbo: ~0,7 s para carregar).
        if (d->active == d->local) {
            d->local->setCycleActive(true);
            d->local->preload();
        }
    });
    connect(d->machine, &DictationStateMachine::stateChanged, this,
            [this](DictationStateMachine::State s) { Q_EMIT stateChanged(stateName(s)); });

    // ---- Análise de fala (VAD), antes de qualquer serviço -------------
    connect(d->machine, &DictationStateMachine::analysisRequested, this,
            [this](quint64 id, const QString &wav) {
                // A análise dura milissegundos; usa o visual de "transcrevendo".
                d->overlay->showTranscribing();
                d->tray->setStatus(TrayIcon::Status::Working);
                VadParams params;
                params.threshold = d->settings->vadThreshold();
                params.paddingMs = d->settings->vadPaddingMs();
                params.minSpeechMs = d->settings->vadMinSpeechMs();
                QString trimTo = wav;
                trimTo.replace(QRegularExpression(QStringLiteral("\\.wav$")), QStringLiteral(".recorte.wav"));
                d->vad->analyze(wav, params, trimTo, [this, id](const VadResult &r) {
                    if (d->machine->runId() != id) {
                        return;
                    }
                    if (!r.ok) {
                        d->machine->onAnalysisFailed();
                        return;
                    }
                    d->speechMs = r.speechMs;
                    d->trimmedPath = r.trimmedPath;
                    d->machine->onAnalysisFinished(r.speechMs, r.trimmedPath);
                });
            });
    connect(d->machine, &DictationStateMachine::analysisCancelRequested, this,
            [this](quint64) { d->vad->cancel(); });
    connect(d->machine, &DictationStateMachine::stopCaptureRequested, d->recorder,
            &AudioRecorder::stop);
    connect(d->machine, &DictationStateMachine::stopCaptureRequested, this,
            [this] { d->sounds->play(FeedbackSounds::Kind::Stop); });
    connect(d->machine, &DictationStateMachine::abortCaptureRequested, d->recorder,
            &AudioRecorder::abort);

    connect(d->recorder, &AudioRecorder::captureStarted, this, [this](quint64) {
        d->overlay->markLive();
        d->machine->onCaptureStarted();
    });
    connect(d->recorder, &AudioRecorder::levelChanged, d->overlay, &OverlayController::setLevel);
    connect(d->recorder, &AudioRecorder::captureFailed, this,
            [this](quint64, const QString &message) { d->machine->onCaptureFailed(message); });
    connect(d->recorder, &AudioRecorder::captureFinished, this,
            [this](quint64, const QString &path, double seconds) {
                d->machine->onCaptureFinalized(path, seconds);
            });

    connect(d->machine, &DictationStateMachine::transcriptionRequested, this,
            [this](quint64, const QString &wav) {
                // Modelo local ainda carregando (a pré-carga não terminou):
                // a cápsula diz isso, em vez de "transcrevendo" parado.
                if (d->active == d->local && !d->local->isLoaded()) {
                    d->overlay->showLoadingModel();
                } else {
                    d->overlay->showTranscribing();
                }
                d->tray->setStatus(TrayIcon::Status::Working);
                if (!d->active) {
                    d->machine->onTranscriptionFailed(
                        QStringLiteral("Nenhum serviço de transcrição configurado."));
                    return;
                }
                // Modelo e Vocabulário já estão no provedor (applyLiveSettings):
                // cada um da nuvem recebe o Vocabulário no campo que entende
                // (`prompt` com ponto final na Groq, `hotwords` no servidor
                // próprio, lista nos outros), e as palavras personalizadas
                // vão junto, no fim (F7.2).
                ITranscriptionProvider::Options options;
                options.language = d->settings->language();
                d->active->transcribe(wav, options);
            });
    connect(d->machine, &DictationStateMachine::transcriptionCancelRequested, this,
            [this](quint64) {
                if (d->active) {
                    d->active->cancel();
                }
            });

    auto wireProvider = [this](ITranscriptionProvider *provider) {
        connect(provider, &ITranscriptionProvider::finished, this,
                [this](const TranscriptionResult &result) {
                    d->notice = result.notice;
                    d->cycle.rawText = result.text;
                    d->cycle.provider = result.provider;
                    d->cycle.model = result.model;
                    d->cycle.latencyMs = result.latency.count();
                    // Com histórico, o áudio vai para ele na hora do registro;
                    // sem histórico, é apagado já, como na 0.1.0.
                    if (!historyActive()) {
                        cleanupAudio();
                    }
                    // Lido a cada ciclo, sem cópia guardada: assim a regra
                    // nova vale no ditado seguinte ao reloadSettings, sem
                    // depender do applyLiveSettings().
                    // Etapas de texto em ordem fixa (guardas → hesitações →
                    // palavras personalizadas → substituições). Lidas a cada
                    // ciclo, sem cópia guardada: o reloadSettings basta.
                    const TextOutcome outcome = TextPipeline::process(result.text, textContext());
                    if (outcome.noSpeech) {
                        qCInfo(SURR_TEXT) << "transcrição descartada:" << outcome.reason;
                        d->machine->onTranscriptionRejectedAsNoSpeech();
                        return;
                    }
                    d->machine->onTranscriptionSucceeded(outcome.text);
                });
        connect(provider, &ITranscriptionProvider::failed, this,
                [this](const TranscriptionFailure &failure) {
                    // Cancelamento (o usuário pediu) e resposta que chega depois
                    // de o ciclo acabar não são falha de transcrição: o ciclo já
                    // foi encerrado e limpo pelo cycleAborted. Sem esta guarda,
                    // cancelar virava registro "failed" e, com a Groq, uma
                    // resposta atrasada podia adotar o WAV do ditado seguinte
                    // (achados da revisão da 0.2).
                    if (failure.kind == TranscriptionError::Cancelled
                        || d->machine->state() != DictationStateMachine::State::Transcribing) {
                        return;
                    }
                    d->cycle.error = failure.message;
                    if (d->active) {
                        d->cycle.provider = d->active->id();
                    }
                    // Falha com áudio guardado: dá para retranscrever depois.
                    record(QStringLiteral("failed"), QString());
                    cleanupAudio();
                    d->machine->onTranscriptionFailed(failure.message);
                });
    };
    wireProvider(d->cloud);
    wireProvider(d->local);
    connect(d->local, &LocalProvider::loadedChanged, this, [this](bool loaded, const QString &backend) {
        if (d->active == d->local) {
            d->tray->setModelState(loaded ? QStringLiteral("Modelo carregado (%1)").arg(backend)
                                          : QStringLiteral("Modelo fora da memória"));
        }
        if (loaded && d->machine->state() == DictationStateMachine::State::Transcribing) {
            d->overlay->showTranscribing();
        }
    });

    // ---- Pós-processamento por LLM ---------------------------------------
    // Qualquer falha (sem provedor, chave recusada, prazo, resposta vazia ou
    // absurda) entrega o texto anterior, com aviso na cápsula.
    connect(d->machine, &DictationStateMachine::postProcessRequested, this, [this](quint64 id, const QString &text) {
        d->overlay->showRefining();
        if (!d->settings->postProcessEnabled() || d->settings->postProcessProvider().isEmpty()) {
            d->notice = PostProcessor::noticeFor(QStringLiteral("not_configured"));
            d->machine->onPostProcessFailed(d->notice);
            return;
        }
        const PostProcessConfig config = postProcessConfig();
        d->cycle.promptName = config.promptName;
        d->cycle.llmProvider = config.providerId;
        d->post->run(config, text, [this, id](const PostProcessOutcome &o) {
            if (d->machine->runId() != id || d->machine->state() != DictationStateMachine::State::PostProcessing) {
                return;
            }
            d->cycle.llmModel = o.model;
            if (!o.ok) {
                d->notice = PostProcessor::noticeFor(o.failure);
                d->machine->onPostProcessFailed(d->notice);
                return;
            }
            d->cycle.postProcessed = true;
            qCInfo(SURR_APP) << "texto refinado em" << o.latencyMs << "ms por" << d->cycle.llmProvider;
            // As substituições exatas rodam de novo: a grafia que o usuário
            // fixou vale também para o que o LLM devolveu.
            d->machine->onPostProcessFinished(TextPipeline::afterPostProcess(o.text, textContext()));
        });
    });
    connect(d->machine, &DictationStateMachine::postProcessCancelRequested, this, [this](quint64) { d->post->cancel(); });

    // Antes de entregar: gancho do usuário (se ligado), espaço final (se
    // ligado) e o registro no histórico — nesta ordem (F.4, passos 7 a 10).
    // O registro vem ANTES da entrega: uma colagem que falhe não perde nada.
    connect(d->machine, &DictationStateMachine::deliveryRequested, this,
            [this](quint64 id, const QString &text) {
                auto deliver = [this, id](const QString &finalText) {
                    if (d->machine->runId() != id
                        || d->machine->state() != DictationStateMachine::State::Delivering) {
                        return;
                    }
                    const QString out = TextPipeline::withTrailingSpace(finalText, d->settings->trailingSpace());
                    record(QStringLiteral("ok"), out);
                    d->lastText = out;
                    d->tray->setLastTranscriptionAvailable(true);
                    d->delivery->deliver(id, out);
                };
                if (!d->settings->hookEnabled()) {
                    deliver(text);
                    return;
                }
                const QString path = d->settings->hookPath().isEmpty() ? UserHook::defaultPath()
                                                                       : d->settings->hookPath();
                d->hook->run(path, text, [deliver](const QString &result, bool, const QString &) { deliver(result); });
            });
    connect(d->delivery, &DeliveryCoordinator::finished, this,
            [this](quint64, bool pasted, const QString &note) {
                if (d->copyingLast) {
                    d->copyingLast = false;
                    d->delivery->setAutoPaste(d->settings->autoPaste());
                    return;
                }
                if (!note.isEmpty()) {
                    d->overlay->showSuccess(note);
                } else if (!d->notice.isEmpty()) {
                    d->overlay->showNotice(d->notice);
                } else {
                    d->overlay->showSuccess(QString());
                }
                d->machine->onDeliveryFinished(pasted);
            });
    connect(d->delivery, &DeliveryCoordinator::failed, this,
            [this](quint64, const QString &message) {
                if (d->copyingLast) {
                    d->copyingLast = false;
                    d->delivery->setAutoPaste(d->settings->autoPaste());
                    return;
                }
                d->machine->onDeliveryFailed(message);
            });

    connect(d->machine, &DictationStateMachine::cycleCompleted, this,
            [this](quint64 id, const QString &, bool pasted) {
                // O WAV do ciclo sai sempre do diretório de runtime: o
                // histórico já o adotou (moveu) se era para guardar; senão
                // (guardar áudio desligado, histórico pausado no meio do
                // ciclo), ele ficaria para trás — achado da revisão da 0.2.
                cleanupAudio();
                d->tray->setStatus(TrayIcon::Status::Idle);
                finishCycle(id, pasted ? QStringLiteral("delivered") : QStringLiteral("copied"));
            });
    connect(d->machine, &DictationStateMachine::cycleAborted, this,
            [this](quint64, DictationStateMachine::AbortReason reason, const QString &message) {
                // "Sem fala" vira registro com o áudio, para o usuário poder
                // conferir o que foi descartado; antes de o áudio ser apagado.
                if (reason == DictationStateMachine::AbortReason::NoSpeech) {
                    record(QStringLiteral("no_speech"), QString());
                }
                cleanupAudio();
                d->tray->setStatus(TrayIcon::Status::Idle);
                using Reason = DictationStateMachine::AbortReason;
                finishCycle(d->machine->runId(),
                            reason == Reason::TooShort       ? QStringLiteral("too_short")
                            : reason == Reason::NoSpeech     ? QStringLiteral("no_speech")
                            : reason == Reason::Cancelled
                                    || reason == Reason::ShuttingDown
                                ? QStringLiteral("cancelled")
                                : QStringLiteral("failed"));
                if (reason == Reason::ShuttingDown) {
                    return;
                }
                if (reason == Reason::NoSpeech) {
                    // Aviso neutro, não erro: falar baixo ou nada não é falha.
                    d->overlay->showNotice(message);
                    return;
                }
                if (message.isEmpty()) {
                    d->overlay->dismiss();
                    return;
                }
                // Erro nunca vira texto colado no documento do usuário: fica
                // só na cápsula.
                d->sounds->play(FeedbackSounds::Kind::Error);
                d->overlay->showError(message);
            });

    // ---- Bandeja -------------------------------------------------------
    connect(d->tray, &TrayIcon::settingsRequested, this, &ApplicationController::openSettings);
    connect(d->tray, &TrayIcon::authorizePasteRequested, this,
            &ApplicationController::authorizePaste);
    connect(d->tray, &TrayIcon::autostartToggled, this, [this](bool enabled) {
        d->settings->setAutostart(enabled);
        d->settings->save();
    });
    connect(d->tray, &TrayIcon::quitRequested, this, &ApplicationController::shutdown);
    connect(d->tray, &TrayIcon::copyLastRequested, this, &ApplicationController::copyLastTranscription);
    connect(d->tray, &TrayIcon::historyRequested, this, [this] { openSettingsPage(QStringLiteral("historico")); });
    connect(d->tray, &TrayIcon::fileRequested, this, [this] { openSettingsPage(QStringLiteral("arquivo")); });
    connect(d->tray, &TrayIcon::historyPauseToggled, this, &ApplicationController::setHistoryPaused);
    if (d->updates) {
        connect(d->tray, &TrayIcon::updateRequested, d->updates, &UpdateManager::install);
        connect(d->tray, &TrayIcon::updateNotesRequested, d->updates, &UpdateManager::openNotes);
        connect(d->tray, &TrayIcon::updateSkipRequested, d->updates, &UpdateManager::skip);
    }
    d->tray->setLastTranscriptionAvailable(d->history->isOpen() && !d->history->lastOk().finalText.isEmpty());

    // Caminho próprio: /MainApplication já pertence ao KDBusService
    // (interface org.freedesktop.Application), e registrar por cima falha.
    wireModels();

    if (!QDBusConnection::sessionBus().registerObject(
            QStringLiteral("/Control"), QStringLiteral("br.com.cepify.Surr.Control"), this,
            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals)) {
        qCWarning(SURR_APP) << "não foi possível exportar a interface de controle";
    }

    if (d->updates) {
        d->updates->start();
    }
    d->ready = true;
    qCInfo(SURR_APP) << "surr" << SURR_VERSION_STRING << "pronto";
    return true;
}

void ApplicationController::wireModels()
{
    connect(d->models, &ModelStore::stateChanged, this, [this](const QString &id, ModelStore::State s) {
        Q_EMIT modelStateChanged(id, ModelStore::stateName(s));
        // O modelo escolhido ficou pronto (ou sumiu): refaz a escolha do
        // serviço, que é quem decide "Configuração pendente" na bandeja.
        if (id == d->settings->localModel()) {
            applyLiveSettings();
            selectActiveProvider();
        }
    });
    connect(d->downloader, &ModelDownloader::progress, this,
            [this](const QString &id, qint64 got, qint64 total) { Q_EMIT modelDownloadProgress(id, got, total); });
    connect(d->downloader, &ModelDownloader::finished, this, [this](const QString &id, const QString &) {
        d->models->markVerified(id);
        d->models->setDownloading(id, false);
    });
    connect(d->downloader, &ModelDownloader::failed, this,
            [this](const QString &id, const QString &code, const QString &) {
                d->models->setDownloading(id, false);
                if (code != QLatin1String("cancelled")) {
                    d->tray->notify(QStringLiteral("Surr"),
                                    QStringLiteral("O download do modelo falhou. Tente de novo em Configurações → Modelos locais."),
                                    true);
                }
            });

    connect(d->llmInstaller, &LlmModelInstaller::progress, this,
            [this](const QString &id, qint64 done, qint64 total) { Q_EMIT postProcessModelProgress(id, done, total); });
    connect(d->llmInstaller, &LlmModelInstaller::failed, this, [](const QString &id, const QString &code) {
        qCWarning(SURR_APP) << "a instalação do modelo de pós-processamento" << id << "falhou:" << code;
    });
    connect(d->llmInstaller, &LlmModelInstaller::stateChanged, this,
            [this](const QString &id, const QString &state, const QString &message) {
                Q_EMIT postProcessModelStateChanged(id, state, message);
                // São minutos de download, e a janela pode ter sido fechada:
                // o aviso diz o fim, como o do download de um modelo de voz.
                if (state == QLatin1String("done")) {
                    qCInfo(SURR_APP) << "modelo de pós-processamento" << id << "instalado no Ollama";
                    d->tray->notify(QStringLiteral("Surr"),
                                    QStringLiteral("O modelo do surr foi instalado no Ollama. Escolha-o em "
                                                   "Configurações → Pós-processamento."),
                                    false);
                } else if (state == QLatin1String("failed")) {
                    d->tray->notify(QStringLiteral("Surr"), message, true);
                }
            });
}

PostProcessConfig ApplicationController::postProcessConfig() const
{
    return Services::postProcessConfig(*d->settings, *d->secrets);
}

TextContext ApplicationController::textContext() const
{
    TextContext c;
    c.vocabulary = d->settings->hotwords();
    c.customWords = d->settings->customWords();
    c.customWordsThreshold = d->settings->customWordsThreshold();
    c.removeFillers = d->settings->fillerRemoval();
    c.replacements = d->settings->replacements();
    c.speechMs = d->machine->analysisEnabled() ? d->speechMs : -1;
    return c;
}

bool ApplicationController::historyActive() const
{
    return d->history && d->history->isOpen() && !d->history->isReadOnly() && d->settings->historyEnabled()
        && !d->settings->historyPaused();
}

void ApplicationController::record(const QString &status, const QString &finalText)
{
    if (!historyActive() || d->cycle.recorded) {
        return;
    }
    d->cycle.recorded = true;
    const QString wav = d->recorder->currentPath();
    HistoryEntry e;
    e.createdAt = QDateTime::currentDateTimeUtc();
    e.source = QStringLiteral("dictation");
    e.rawText = d->cycle.rawText;
    e.finalText = finalText;
    e.provider = !d->cycle.provider.isEmpty() ? d->cycle.provider : (d->active ? d->active->id() : QString());
    e.model = d->cycle.model;
    if (e.model.isEmpty()) {
        // Falha antes da resposta: o modelo é o que estava configurado.
        e.model = d->active == d->local ? d->local->modelId() : d->cloud->model();
    }
    e.language = d->settings->language();
    const qint64 size = QFileInfo(wav).size();
    e.durationMs = size > 44 ? (size - 44) / 32 : 0;
    e.speechMs = d->speechMs;
    e.latencyMs = d->cycle.latencyMs;
    e.status = status;
    e.error = d->cycle.error;
    e.postProcessed = d->cycle.postProcessed;
    e.promptName = d->cycle.promptName;
    e.llmProvider = d->cycle.llmProvider;
    e.llmModel = d->cycle.llmModel;
    // A gravação original (não o recorte do VAD): permite retranscrever sem
    // VAD depois. Sem "guardar áudio", o arquivo segue o caminho de sempre.
    if (d->settings->historyKeepAudio() && QFile::exists(wav)) {
        e.audioFile = d->history->adoptRecording(wav, e.createdAt);
    }
    if (d->history->insert(e) > 0) {
        Q_EMIT historyChanged();
    } else {
        // A gravação já foi movida para o histórico: sem o registro, ela
        // ficaria órfã, fora do alcance da retenção.
        if (!e.audioFile.isEmpty()) {
            QFile::remove(d->history->recordingPath(e.audioFile));
        }
        qCWarning(SURR_APP) << "não foi possível registrar o ditado no histórico";
    }
}

void ApplicationController::finishCycle(quint64 runId, const QString &result)
{
    if (d->local) {
        d->local->setCycleActive(false);
    }
    if (!d->trimmedPath.isEmpty() && !d->settings->debugKeepAudio()) {
        QFile::remove(d->trimmedPath);
    }
    d->trimmedPath.clear();
    qCInfo(SURR_APP) << "ciclo" << runId << "terminou:" << result;
    Q_EMIT cycleFinished(runId, result);
    if (d->quitWhenIdle && !d->shuttingDown) {
        // O supervisor da atualização esperava este ditado terminar.
        QTimer::singleShot(0, this, &ApplicationController::shutdown);
    }
}

void ApplicationController::applyLiveSettings()
{
    if (InterfaceLanguage::apply(d->settings->interfaceLanguage())) {
        d->tray->retranslate();
    }
    if (d->updates) {
        d->updates->setAutomatic(d->settings->updateCheckAutomatically());
    }
    d->machine->setMinimumHoldMs(d->settings->minimumHoldMs());
    d->recorder->setDeviceId(d->settings->inputDeviceId());
    d->tray->setAutostartEnabled(d->settings->autostart());
    d->tray->setHistoryPaused(d->settings->historyPaused());
    d->sounds->setEnabled(d->settings->soundsEnabled());
    d->sounds->setVolume(d->settings->soundVolume());
    d->sounds->setOutputDevice(d->settings->soundOutputDevice());
    // A nuvem recebe endereço, chave, modelo e Vocabulário do provedor
    // escolhido; o modelo local, o vocabulário (quando aceita).
    Services::configureCloud(d->cloud, Services::cloudProviderId(*d->settings), QString(), *d->settings,
                             *d->secrets);
    {
        const QStringList custom = CustomWords(d->settings->customWords()).terms();
        QStringList vocab;
        for (const QString &h : d->settings->hotwords().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            vocab << h.trimmed();
        }
        vocab << custom;
        vocab.removeAll(QString());
        d->local->setVocabulary(vocab);
    }
    d->delivery->setAutoPaste(d->settings->autoPaste());
    d->delivery->setTerminalMode(d->settings->terminalPasteMode());
    d->delivery->setPasteDelayMs(d->settings->pasteDelayMs());

    // --- 0.2 ---
    using Mode = DictationStateMachine::ShortcutMode;
    const QString mode = d->settings->shortcutMode();
    d->machine->setShortcutMode(mode == QLatin1String("toggle")   ? Mode::Toggle
                                : mode == QLatin1String("hybrid") ? Mode::Hybrid
                                                                  : Mode::Hold);
    d->machine->setHybridTapMs(d->settings->hybridTapMs());
    // O VAD só entra se houver motor: sem ele, falha aberta de qualquer jeito,
    // e o ciclo pularia uma etapa à toa.
    d->machine->setAnalysisEnabled(d->settings->vadEnabled() && !EnginePaths::engine().isEmpty());
    d->machine->setMinSpeechMs(d->settings->vadMinSpeechMs());
    d->machine->setPostProcessAlways(d->settings->postProcessEnabled() && d->settings->postProcessAlways()
                                     && !d->settings->postProcessProvider().isEmpty());
    d->vad->setModelPath(EnginePaths::vadModel());

    const QString model = d->settings->localModel();
    d->local->setModel(model, d->models->filePath(model));
    if (d->models->state(model) != ModelStore::State::Ready) {
        // Arquivo ausente, baixando ou corrompido: o serviço não está pronto.
        d->local->setModel(model, QString());
    }
    d->local->setAccelerator(d->settings->localAccelerator());
    d->local->setGpuDevice(d->settings->localGpuDevice());
    d->local->setThreads(d->settings->localThreads());
    d->local->setUnloadMinutes(d->settings->localUnloadMinutes());
    if (d->shortcuts) {
        d->shortcuts->setOptionalShortcuts(d->settings->postProcessShortcutEnabled(),
                                           d->settings->cancelShortcutEnabled());
    }

    // --- 0.4: a cápsula personalizada ---
    CapsuleAppearance look;
    look.style = d->settings->capsuleStyle();
    look.color = d->settings->capsuleColor();
    look.size = d->settings->capsuleSize();
    look.position = d->settings->capsulePosition();
    look.theme = d->settings->capsuleTheme();
    d->overlay->setAppearance(look);
}

void ApplicationController::applySecrets()
{
    d->secrets->refresh();
    // A própria ou, sem ela, a do Pós-processamento do mesmo provedor
    // (chave emprestada, só no endereço oficial).
    d->cloud->setApiKey(
        Services::transcriptionKey(Services::cloudProviderId(*d->settings), *d->settings, *d->secrets).key);
}

void ApplicationController::selectActiveProvider()
{
    // Local ou a nuvem; o provedor da nuvem já foi escolhido no
    // applyLiveSettings (configureCloud).
    d->active = d->settings->provider() == QLatin1String(LocalProvider::kId)
        ? static_cast<ITranscriptionProvider *>(d->local)
        : d->cloud;
    // Saiu do Local: o motor não fica segurando memória à toa.
    if (d->active != d->local && d->local->isLoaded()) {
        d->local->unload();
    }
    d->tray->setProviderName(d->active->displayName());
    d->tray->setModelState(d->active != d->local ? QString()
                           : d->local->isLoaded() ? QStringLiteral("Modelo carregado")
                                                  : QStringLiteral("Modelo fora da memória"));
    d->tray->setStatus(d->active->isConfigured() ? TrayIcon::Status::Idle
                                                 : TrayIcon::Status::Unconfigured);
}

void ApplicationController::reloadSettings()
{
    // O reparse é obrigatório: o KConfig deste processo tem a cópia lida na
    // partida e não percebe que a janela de configurações gravou por cima.
    d->settings->reload();
    applyLiveSettings();
    // A chave é cópia como qualquer outro valor, e é a única que outro
    // processo grava: a janela de configurações escreve direto no KWallet.
    // Sem reler aqui, o daemon segue com a que leu na partida — nenhuma, no
    // primeiro uso — e o ditado acusa "chave não configurada" enquanto o
    // "Testar conexão" da janela, que usa a chave nova, diz OK.
    applySecrets();
    selectActiveProvider();
    qCInfo(SURR_APP) << "configurações recarregadas a pedido da janela de configurações";
}

void ApplicationController::cleanupAudio()
{
    if (d->settings->debugKeepAudio()) {
        return;
    }
    // Não deixar áudio do usuário para trás.
    const QString path = d->recorder->currentPath();
    if (!path.isEmpty()) {
        QFile::remove(path);
    }
    if (!d->trimmedPath.isEmpty()) {
        QFile::remove(d->trimmedPath);
    }
}

void ApplicationController::openSettings()
{
    // Processo separado de propósito: este processo chamou
    // LayerShellQt::Shell::useLayerShell(), que transforma TODA janela sua em
    // superfície de layer-shell — o que arruinaria uma janela de
    // configurações normal (sem decoração, ancorada, sem barra de tarefas).
    QProcess::startDetached(QCoreApplication::applicationFilePath(),
                            {QStringLiteral("--settings")});
}

void ApplicationController::openSettingsPage(const QString &page)
{
    // Instância de teste nunca abre janela na área de trabalho do usuário.
    if (!d->options.instance.isEmpty()) {
        return;
    }
    QProcess::startDetached(QCoreApplication::applicationFilePath(),
                            {QStringLiteral("--settings"), QStringLiteral("--page"), page});
}

void ApplicationController::authorizePaste()
{
    if (d->machine->isBusy()) {
        d->tray->notify(QStringLiteral("Surr"),
                        QStringLiteral("Aguarde o ditado terminar para reconfigurar a permissão."));
        return;
    }
    d->session->close();
    d->session->open(QString(), /*interactive=*/true);
}

void ApplicationController::configureShortcut()
{
    // Quem decide o gatilho é o compositor; isto abre a tela do sistema
    // onde o usuário troca a tecla.
    d->shortcuts->configure();
}

QString ApplicationController::triggerDescription() const
{
    return d->shortcuts ? d->shortcuts->triggerDescription() : QString();
}

void ApplicationController::startDictation(bool postProcess) { d->machine->startExternal(postProcess); }
void ApplicationController::stopDictation() { d->machine->stopExternal(); }
void ApplicationController::toggleDictation(bool postProcess) { d->machine->toggleExternal(postProcess); }
void ApplicationController::cancelDictation() { d->machine->cancel(); }

QString ApplicationController::status() const
{
    QString model = QStringLiteral("-");
    if (d->active == d->local) {
        model = d->local->modelId() + (d->local->isLoaded() ? QStringLiteral(" (carregado)")
                                                            : QStringLiteral(" (ocioso)"));
    }
    return QStringLiteral("estado=%1 servico=%2 modelo=%3")
        .arg(stateName(d->machine->state()), d->active ? d->active->id() : QStringLiteral("-"), model);
}

void ApplicationController::downloadModel(const QString &id)
{
    const ModelEntry *e = d->models->catalog().find(id);
    if (!e || d->downloader->isActive(id)) {
        return;
    }
    d->models->setDownloading(id, true);
    DownloadSpec spec{e->id, e->url(), d->models->directory(), e->file, e->bytes, e->sha256};
    if (!d->downloader->start(spec)) {
        d->models->setDownloading(id, false);
    }
}

void ApplicationController::cancelModelDownload(const QString &id) { d->downloader->cancel(id); }

void ApplicationController::deleteModel(const QString &id)
{
    // O modelo em uso pelo motor não pode sumir debaixo dele (mmap).
    if (id == d->local->modelId() && d->local->isLoaded()) {
        d->local->unload();
    }
    d->models->remove(id);
}

QString ApplicationController::modelStates() const
{
    QJsonObject o;
    for (const ModelEntry &e : d->models->catalog().models()) {
        o.insert(e.id, ModelStore::stateName(d->models->state(e.id)));
    }
    for (const QString &c : d->models->customModels()) {
        o.insert(c, QStringLiteral("ready"));
    }
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void ApplicationController::installPostProcessModel(const QString &id, const QString &ollamaUrl)
{
    const PostProcessModelEntry *e = d->models->catalog().findPostProcessModel(id);
    if (!e) {
        return;
    }
    qCInfo(SURR_APP) << "instalando o modelo de pós-processamento" << id;
    d->llmInstaller->start(*e, ollamaUrl);
}

void ApplicationController::cancelPostProcessModel(const QString &id) { d->llmInstaller->cancel(id); }

QString ApplicationController::postProcessModelStates() const
{
    QJsonObject o;
    for (const PostProcessModelEntry &e : d->models->catalog().postProcessModels()) {
        o.insert(e.id, QJsonObject{{QStringLiteral("state"), d->llmInstaller->state(e.id)},
                                   {QStringLiteral("message"), d->llmInstaller->message(e.id)}});
    }
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void ApplicationController::setHistoryPaused(bool paused)
{
    d->settings->setHistoryPaused(paused);
    d->settings->save();
    d->tray->setHistoryPaused(paused);
}

void ApplicationController::copyLastTranscription()
{
    // Da memória primeiro (é o último desta sessão, mesmo com o histórico
    // pausado ou desligado); do histórico só depois de um reinício.
    QString text = d->lastText;
    if (text.isEmpty() && d->history && d->history->isOpen()) {
        text = d->history->lastOk().finalText;
    }
    if (text.isEmpty() || d->machine->isBusy()) {
        return;
    }
    // Só cópia: nunca colar sozinho algo que o usuário não acabou de ditar.
    d->copyingLast = true;
    d->delivery->setAutoPaste(false);
    d->delivery->deliver(0, text);
}

QString ApplicationController::version() const { return QStringLiteral(SURR_VERSION_STRING); }

QString ApplicationController::health() const
{
    const QJsonObject o{{QStringLiteral("version"), QStringLiteral(SURR_VERSION_STRING)},
                        {QStringLiteral("ready"), d->ready && !d->shuttingDown},
                        {QStringLiteral("shortcut"), d->shortcutState}};
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void ApplicationController::checkForUpdates()
{
    if (d->updates) {
        d->updates->checkNow();
    }
}

QString ApplicationController::updateStatus() const
{
    return d->updates ? d->updates->statusJson() : QStringLiteral("{\"state\":\"idle\",\"enabled\":false}");
}

void ApplicationController::installUpdate()
{
    if (d->updates) {
        d->updates->install();
    }
}

void ApplicationController::skipUpdate()
{
    if (d->updates) {
        d->updates->skip();
    }
}

void ApplicationController::quitForUpdate()
{
    if (d->shuttingDown) {
        return;
    }
    qCInfo(SURR_APP) << "saindo para a atualização" << (d->machine->isBusy() ? "depois do ditado em curso" : "agora");
    if (d->machine->isBusy()) {
        d->quitWhenIdle = true;
        return;
    }
    shutdown();
}

bool ApplicationController::cancelQuitForUpdate()
{
    if (d->shuttingDown) {
        return false;
    }
    if (d->quitWhenIdle) {
        qCInfo(SURR_APP) << "atualização adiada: o daemon fica";
    }
    d->quitWhenIdle = false;
    return true;
}

void ApplicationController::shutdown()
{
    d->shuttingDown = true;
    d->machine->requestShutdown();
    cleanupAudio();
    d->injector->detach();
    d->session->close();
    d->local->unload();
    d->vad->stop();
    // Sem save() aqui de propósito. O único ponto em que o daemon escreve
    // configuração é o autostart da bandeja, que já sincroniza na hora; um
    // sync na saída só teria o efeito de despejar a cópia em memória por
    // cima do que a janela de configurações tivesse acabado de gravar.
    QCoreApplication::quit();
}

} // namespace surr
