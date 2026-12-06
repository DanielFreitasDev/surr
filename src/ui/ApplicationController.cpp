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

#include <KLocalizedString>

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
/// Delay before warming up the portal session. The authorization dialog
/// steals focus; asking for it in the middle of a dictation would make the
/// Ctrl+V land in the wrong window. Asking right after startup clears the way.
constexpr int kPortalWarmupMs = 1500;
/// Maximum number of EIS reconnections before giving up and staying copy-only.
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

    /// A single client for the cloud: whichever catalog provider is selected,
    /// reconfigured on every reload (never in the middle of a request).
    CloudProvider *cloud = nullptr;
    LocalProvider *local = nullptr;
    ITranscriptionProvider *active = nullptr;

    // 0.2
    VadAnalyzer *vad = nullptr;
    ModelStore *models = nullptr;
    ModelDownloader *downloader = nullptr;
    LlmModelInstaller *llmInstaller = nullptr;
    /// Of the current cycle: the speech measured by the VAD (-1 = not measured)
    /// and the generated trim, which is deleted at the end of the cycle.
    qint64 speechMs = -1;
    QString trimmedPath;
    /// Notice that accompanies the delivery (e.g. "the GPU failed; transcribed on the CPU").
    QString notice;
    /// Last delivered transcription, for "Copy last transcription" when the
    /// history is off. In memory only.
    QString lastText;
    /// "Copy last transcription" in progress: the delivery is copy-only, and
    /// automatic paste goes back to what it was when it finishes.
    bool copyingLast = false;

    HistoryStore *history = nullptr;
    UserHook *hook = nullptr;
    PostProcessor *post = nullptr;
    QTimer *retention = nullptr;
    /// Of the current cycle, for the history record. Never goes to the log.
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

    // 0.9: update. The test daemon (--instance) has none: it never goes out to
    // the network nor shows a notice on anyone's desktop.
    UpdateManager *updates = nullptr;
    /// start() finished: this is the "ready" of health(), which the supervisor requires.
    bool ready = false;
    /// The shortcut in the portal: pending, bound, failed or off (no portal).
    QString shortcutState = QStringLiteral("pending");
    /// The supervisor asked to quit: quits at the end of the dictation in progress.
    bool quitWhenIdle = false;
    // The portal watcher reports the same thing when the service debuts and
    // when it restarts; without this flag the two cases cannot be told apart.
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
    // The proxy must be set before any request: on a network that requires
    // it, autostart does not inherit the shell variables.
    ProxyResolver::applyToApplication();

    d->settings = new Settings(this);
    d->secrets = new SecretStore(this);
    d->nam = new QNetworkAccessManager(this);

    d->machine = new DictationStateMachine(this);
    // No debounce: auto-repeat does not come through the portal (measured), and
    // a 60 ms delay at the end of recording buys nothing here.
    d->machine->setReleaseDebounceMs(0);

    d->recorder = new AudioRecorder(this);

    d->overlay = new OverlayController(this);
    d->sounds = new FeedbackSounds(this);
    if (!d->overlay->initialize()) {
        qCWarning(SURR_UI) << "the capsule could not be created; continuing without it";
    }

    // The test instance does not show up in the user's tray.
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
    // 0.6: the surr post-processing model goes to Ollama. Its own downloader,
    // so it never enters the ModelStore of the speech models; the file stays
    // in the cache only until Ollama keeps its own copy.
    d->llmInstaller = new LlmModelInstaller(d->nam, this);
    d->llmInstaller->setAllowedHosts(d->models->catalog().allowedHosts());
    d->llmInstaller->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
                                       + QStringLiteral("/surr/llm"));

    // 0.9: an update that stopped halfway leaves a mark. It is resolved before
    // opening the history, which may need to go back to the pre-swap copy (the
    // new version migrated it, and this one would open it read-only).
    if (d->options.instance.isEmpty()) {
        const QString pending = UpdateManager::resolvePendingUpdate();
        if (!pending.isEmpty()) {
            d->tray->notify(QStringLiteral("Surr"), pending, false);
        }
    }

    // History: an error here never takes dictation down; without a database,
    // the cycle goes on like 0.1.0 (audio deleted after upload).
    d->hook = new UserHook(this);
    d->post = new PostProcessor(d->nam, this);
    d->history = new HistoryStore(this);
    if (!d->history->open()) {
        qCWarning(SURR_APP) << "history unavailable; dictations continue without a record";
    }
    // Cleanup outside dictation: 1 min after startup and every 6 h; if a cycle
    // is in progress, it waits for the next one.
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

    // All the pieces that keep a copy of the configuration now exist: a single
    // point to feed them, the same one reloadSettings uses later.
    applyLiveSettings();

    // ---- Credentials -------------------------------------------------
    connect(d->secrets, &SecretStore::readyChanged, this, [this](bool) {
        // Imports the key that the previous app left in plain text.
        if (!d->secrets->has(QLatin1String(SecretStore::kGroqKey))
            && !SecretStore::groqKeyComesFromEnvironment()) {
            const QString legacy = SecretStore::findLegacyGroqKey();
            if (!legacy.isEmpty()
                && d->secrets->write(QLatin1String(SecretStore::kGroqKey), legacy)) {
                qCInfo(SURR_APP) << "Groq key imported into KWallet";
            }
        }
        applySecrets();
        selectActiveProvider();

        d->session->setRestoreToken(d->secrets->read(QLatin1String(SecretStore::kRestoreToken)));
        // Only warms up the session if an authorization is already stored; with
        // no token, opening the dialog on its own at startup would steal focus
        // without the user asking.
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

    // ---- Global shortcut ------------------------------------------------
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
        d->tray->setStatus(TrayIcon::Status::Error, i18n("Shortcut unavailable"));
        d->tray->notify(i18n("Global shortcut unavailable"), why, true);
    });
    connect(d->shortcuts, &GlobalShortcutManager::postProcessPressed, d->machine,
            &DictationStateMachine::onPostProcessShortcutPressed);
    connect(d->shortcuts, &GlobalShortcutManager::postProcessReleased, d->machine,
            &DictationStateMachine::onPostProcessShortcutReleased);
    connect(d->shortcuts, &GlobalShortcutManager::cancelPressed, this,
            &ApplicationController::cancelDictation);
    // The optional shortcuts enter the list before the first bind: with them
    // off (the default), the list is the one from 0.1.0 and no dialog opens.
    d->shortcuts->setOptionalShortcuts(d->settings->postProcessShortcutEnabled(),
                                       d->settings->cancelShortcutEnabled());
    if (!d->options.noPortal) {
        d->shortcuts->bind();
    } else {
        d->shortcutState = QStringLiteral("off");
    }

    // ---- Portal session / delivery ------------------------------------
    connect(d->session, &RemoteDesktopSession::restoreTokenChanged, this,
            [this](const QString &token) {
                // Single use: storing the new one is what keeps the permission alive.
                d->secrets->write(QLatin1String(SecretStore::kRestoreToken), token);
            });
    connect(d->session, &RemoteDesktopSession::ready, this, [this](int eisFd) {
        d->clipboard->setSession(d->session->sessionHandle());
        // Survived 60 s: considered stable, and the counter goes back to zero.
        QTimer::singleShot(60'000, this, [this] { d->eisRetries = 0; });
        if (!d->injector->attach(eisFd)) {
            qCWarning(SURR_INJECT) << "could not attach EIS";
        }
        d->tray->setPasteAuthorized(true);
    });
    connect(d->session, &RemoteDesktopSession::failed, this,
            [this](const QString &message, bool) {
                qCInfo(SURR_PORTAL) << "paste session unavailable:" << message;
                d->tray->setPasteAuthorized(false);
            });
    connect(d->session, &RemoteDesktopSession::closed, this, [this] {
        d->clipboard->clearSession();
        d->injector->detach();
        d->tray->setPasteAuthorized(false);
    });
    connect(d->injector, &EisInjector::disconnected, this, [this] {
        // The descriptor is not reusable: the whole session must be redone.
        // With a growing wait and a cap on attempts: without that, a persistent
        // refusal by the compositor turns into a reconnection loop every
        // second, which is what happened in the first version.
        d->clipboard->clearSession();
        // Close HERE, not together with the reopening: this way this path never
        // tears down a session that the portal watcher has already redone while
        // the wait was running. With the `close()` further down, a portal
        // restart triggered both paths and they trampled each other: each
        // teardown fed the next attempt, and in 14 s it produced four sessions
        // and a false "paste unavailable" notification.
        d->session->close();
        if (d->eisRetries >= kMaxEisRetries) {
            qCWarning(SURR_INJECT)
                << "EIS dropped" << d->eisRetries << "times; giving up automatic paste";
            d->tray->setPasteAuthorized(false);
            d->tray->notify(QStringLiteral("Surr"),
                            i18n("Automatic paste became unavailable. "
                                 "The text still goes to the clipboard."),
                            true);
            return;
        }
        const int delayMs = 2000 * (1 << d->eisRetries); // 2 s, 4 s, 8 s
        ++d->eisRetries;
        QTimer::singleShot(delayMs, this, [this] {
            if (d->shuttingDown || d->machine->state() != DictationStateMachine::State::Idle) {
                return;
            }
            // No `close()`: if another path has already redone the session, the
            // guard in open() recognizes it and this request becomes the silence it should be.
            d->session->open(QString(), false);
        });
    });

    // The portal may restart; the session dies with it and must be redone.
    //
    // Careful: WatchForOwnerChange also fires when the service appears for the
    // FIRST time, and at boot that is what happens: autostart brings surr up
    // before xdg-desktop-portal (measured on 2026-08-31: surr pid 3027, portal
    // pid 3052, in the same second). Taking the debut for a restart redid the
    // sessions on top of the ones being born. What tells the two cases apart
    // is having already seen the portal with an owner at some point.
    auto *watcher = new QDBusServiceWatcher(QStringLiteral("org.freedesktop.portal.Desktop"),
                                            QDBusConnection::sessionBus(),
                                            QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &oldOwner, const QString &newOwner) {
                if (d->shuttingDown || d->options.noPortal) {
                    return;
                }
                if (newOwner.isEmpty()) {
                    // It went down: the next time it comes back is a real restart.
                    d->portalSeen = true;
                    return;
                }
                const bool firstAppearance = !d->portalSeen && oldOwner.isEmpty();
                d->portalSeen = true;
                if (firstAppearance) {
                    return;
                }
                qCInfo(SURR_PORTAL) << "the portal restarted; redoing the sessions";
                d->injector->detach();
                d->clipboard->clearSession();
                // Close before reopening: the session died along with the portal,
                // but on this side `active` would stay true and the open() below
                // would give up silently.
                d->session->close();
                d->shortcuts->bind();
                QTimer::singleShot(kPortalWarmupMs, this,
                                   [this] { d->session->open(QString(), false); });
            });

    // ---- State machine -------------------------------------------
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
            // The sound goes out the speaker and comes back through the microphone: whatever
            // reaches it until it ends (plus the output and capture latencies) becomes silence.
            d->recorder->muteUntil(QDateTime::currentMSecsSinceEpoch() + FeedbackSounds::startSoundGuardMs());
        }
        // Preload: the local model loads while the user speaks. By the time the
        // key is released it is already ready (Turbo: ~0.7 s to load).
        if (d->active == d->local) {
            d->local->setCycleActive(true);
            d->local->preload();
        }
    });
    connect(d->machine, &DictationStateMachine::stateChanged, this,
            [this](DictationStateMachine::State s) { Q_EMIT stateChanged(stateName(s)); });

    // ---- Speech analysis (VAD), before any service -------------
    connect(d->machine, &DictationStateMachine::analysisRequested, this,
            [this](quint64 id, const QString &wav) {
                // The analysis takes milliseconds; it uses the "transcribing" visual.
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
                // Local model still loading (the preload has not finished):
                // the capsule says so, instead of a stuck "transcribing".
                if (d->active == d->local && !d->local->isLoaded()) {
                    d->overlay->showLoadingModel();
                } else {
                    d->overlay->showTranscribing();
                }
                d->tray->setStatus(TrayIcon::Status::Working);
                if (!d->active) {
                    d->machine->onTranscriptionFailed(
                        i18n("No transcription service configured."));
                    return;
                }
                // Model and Vocabulary are already in the provider (applyLiveSettings):
                // each cloud one gets the Vocabulary in the field it understands
                // (`prompt` with a final period on Groq, `hotwords` on the own
                // server, a list on the others), and the custom words go along,
                // at the end (F7.2).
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
                    // With history, the audio goes to it at record time;
                    // without history, it is deleted right away, as in 0.1.0.
                    if (!historyActive()) {
                        cleanupAudio();
                    }
                    // Read on every cycle, with no stored copy: this way the
                    // new rule applies to the dictation after reloadSettings, without
                    // depending on applyLiveSettings().
                    // Text stages in a fixed order (guards → hesitations →
                    // custom words → replacements). Read on every
                    // cycle, with no stored copy: reloadSettings is enough.
                    const TextOutcome outcome = TextPipeline::process(result.text, textContext());
                    if (outcome.noSpeech) {
                        qCInfo(SURR_TEXT) << "transcription discarded:" << outcome.reason;
                        d->machine->onTranscriptionRejectedAsNoSpeech();
                        return;
                    }
                    d->machine->onTranscriptionSucceeded(outcome.text);
                });
        connect(provider, &ITranscriptionProvider::failed, this,
                [this](const TranscriptionFailure &failure) {
                    // Cancellation (the user asked for it) and a response that arrives after
                    // the cycle ended are not a transcription failure: the cycle was
                    // already ended and cleaned up by cycleAborted. Without this guard,
                    // cancelling became a "failed" record and, with Groq, a
                    // late response could adopt the WAV of the next dictation
                    // (findings of the 0.2 review).
                    if (failure.kind == TranscriptionError::Cancelled
                        || d->machine->state() != DictationStateMachine::State::Transcribing) {
                        return;
                    }
                    d->cycle.error = failure.message;
                    if (d->active) {
                        d->cycle.provider = d->active->id();
                    }
                    // Failure with the audio kept: it can be re-transcribed later.
                    record(QStringLiteral("failed"), QString());
                    cleanupAudio();
                    d->machine->onTranscriptionFailed(failure.message);
                });
    };
    wireProvider(d->cloud);
    wireProvider(d->local);
    connect(d->local, &LocalProvider::loadedChanged, this, [this](bool loaded, const QString &backend) {
        if (d->active == d->local) {
            d->tray->setModelState(loaded ? i18n("Model loaded (%1)", backend)
                                          : i18n("Model not in memory"));
        }
        if (loaded && d->machine->state() == DictationStateMachine::State::Transcribing) {
            d->overlay->showTranscribing();
        }
    });

    // ---- LLM post-processing ---------------------------------------
    // Any failure (no provider, key refused, timeout, empty or absurd
    // response) delivers the previous text, with a notice in the capsule.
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
            qCInfo(SURR_APP) << "text refined in" << o.latencyMs << "ms by" << d->cycle.llmProvider;
            // The exact replacements run again: the spelling the user
            // fixed also applies to what the LLM returned.
            d->machine->onPostProcessFinished(TextPipeline::afterPostProcess(o.text, textContext()));
        });
    });
    connect(d->machine, &DictationStateMachine::postProcessCancelRequested, this, [this](quint64) { d->post->cancel(); });

    // Before delivering: the user hook (if on), trailing space (if
    // on) and the history record — in this order (F.4, steps 7 to 10).
    // The record comes BEFORE the delivery: a paste that fails loses nothing.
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
                // The cycle WAV always leaves the runtime directory: the
                // history already adopted (moved) it if it was meant to be kept; otherwise
                // (keep audio off, history paused in the middle of the
                // cycle), it would be left behind — finding of the 0.2 review.
                cleanupAudio();
                d->tray->setStatus(TrayIcon::Status::Idle);
                finishCycle(id, pasted ? QStringLiteral("delivered") : QStringLiteral("copied"));
            });
    connect(d->machine, &DictationStateMachine::cycleAborted, this,
            [this](quint64, DictationStateMachine::AbortReason reason, const QString &message) {
                // "No speech" becomes a record with the audio, so the user can
                // check what was discarded; before the audio is deleted.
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
                    // Neutral notice, not an error: speaking softly or not at all is not a failure.
                    d->overlay->showNotice(message);
                    return;
                }
                if (message.isEmpty()) {
                    d->overlay->dismiss();
                    return;
                }
                // An error never becomes text pasted into the user's document: it stays
                // only in the capsule.
                d->sounds->play(FeedbackSounds::Kind::Error);
                d->overlay->showError(message);
            });

    // ---- Tray -------------------------------------------------------
    connect(d->tray, &TrayIcon::settingsRequested, this, &ApplicationController::openSettings);
    connect(d->tray, &TrayIcon::authorizePasteRequested, this,
            &ApplicationController::authorizePaste);
    connect(d->tray, &TrayIcon::autostartToggled, this, [this](bool enabled) {
        d->settings->setAutostart(enabled);
        d->settings->save();
    });
    connect(d->tray, &TrayIcon::quitRequested, this, &ApplicationController::shutdown);
    connect(d->tray, &TrayIcon::copyLastRequested, this, &ApplicationController::copyLastTranscription);
    connect(d->tray, &TrayIcon::historyRequested, this, [this] { openSettingsPage(QStringLiteral("history")); });
    connect(d->tray, &TrayIcon::fileRequested, this, [this] { openSettingsPage(QStringLiteral("file")); });
    connect(d->tray, &TrayIcon::historyPauseToggled, this, &ApplicationController::setHistoryPaused);
    if (d->updates) {
        connect(d->tray, &TrayIcon::updateRequested, d->updates, &UpdateManager::install);
        connect(d->tray, &TrayIcon::updateNotesRequested, d->updates, &UpdateManager::openNotes);
        connect(d->tray, &TrayIcon::updateSkipRequested, d->updates, &UpdateManager::skip);
    }
    d->tray->setLastTranscriptionAvailable(d->history->isOpen() && !d->history->lastOk().finalText.isEmpty());

    // Own path: /MainApplication already belongs to KDBusService
    // (org.freedesktop.Application interface), and registering over it fails.
    wireModels();

    if (!QDBusConnection::sessionBus().registerObject(
            QStringLiteral("/Control"), QStringLiteral("br.com.cepify.Surr.Control"), this,
            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals)) {
        qCWarning(SURR_APP) << "could not export the control interface";
    }

    if (d->updates) {
        d->updates->start();
    }
    d->ready = true;
    qCInfo(SURR_APP) << "surr" << SURR_VERSION_STRING << "ready";
    return true;
}

void ApplicationController::wireModels()
{
    connect(d->models, &ModelStore::stateChanged, this, [this](const QString &id, ModelStore::State s) {
        Q_EMIT modelStateChanged(id, ModelStore::stateName(s));
        // The chosen model became ready (or vanished): redo the choice of
        // service, which is what decides "Setup required" in the tray.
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
                                    i18n("The model download failed. Try again in Settings → Local models."),
                                    true);
                }
            });

    connect(d->llmInstaller, &LlmModelInstaller::progress, this,
            [this](const QString &id, qint64 done, qint64 total) { Q_EMIT postProcessModelProgress(id, done, total); });
    connect(d->llmInstaller, &LlmModelInstaller::failed, this, [](const QString &id, const QString &code) {
        qCWarning(SURR_APP) << "the post-processing model installation" << id << "failed:" << code;
    });
    connect(d->llmInstaller, &LlmModelInstaller::stateChanged, this,
            [this](const QString &id, const QString &state, const QString &message) {
                Q_EMIT postProcessModelStateChanged(id, state, message);
                // It takes minutes to download, and the window may have been closed:
                // the notice says the end, like the one for a speech model download.
                if (state == QLatin1String("done")) {
                    qCInfo(SURR_APP) << "post-processing model" << id << "installed in Ollama";
                    d->tray->notify(QStringLiteral("Surr"),
                                    i18n("The surr model was installed in Ollama. Choose it in "
                                         "Settings → Post-processing."),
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
        // Failure before the response: the model is the one that was configured.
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
    // The original recording (not the VAD trim): it allows re-transcribing without
    // the VAD later. Without "keep audio", the file follows the usual path.
    if (d->settings->historyKeepAudio() && QFile::exists(wav)) {
        e.audioFile = d->history->adoptRecording(wav, e.createdAt);
    }
    if (d->history->insert(e) > 0) {
        Q_EMIT historyChanged();
    } else {
        // The recording was already moved into the history: without the record, it
        // would be orphaned, out of reach of the retention.
        if (!e.audioFile.isEmpty()) {
            QFile::remove(d->history->recordingPath(e.audioFile));
        }
        qCWarning(SURR_APP) << "could not record the dictation in the history";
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
    qCInfo(SURR_APP) << "cycle" << runId << "finished:" << result;
    Q_EMIT cycleFinished(runId, result);
    if (d->quitWhenIdle && !d->shuttingDown) {
        // The update supervisor was waiting for this dictation to finish.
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
    // The cloud gets the address, key, model and Vocabulary of the chosen
    // provider; the local model, the vocabulary (when it accepts one).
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
    // The VAD only enters if there is an engine: without it, it fails open anyway,
    // and the cycle would skip a stage for nothing.
    d->machine->setAnalysisEnabled(d->settings->vadEnabled() && !EnginePaths::engine().isEmpty());
    d->machine->setMinSpeechMs(d->settings->vadMinSpeechMs());
    d->machine->setPostProcessAlways(d->settings->postProcessEnabled() && d->settings->postProcessAlways()
                                     && !d->settings->postProcessProvider().isEmpty());
    d->vad->setModelPath(EnginePaths::vadModel());

    const QString model = d->settings->localModel();
    d->local->setModel(model, d->models->filePath(model));
    if (d->models->state(model) != ModelStore::State::Ready) {
        // File missing, downloading or corrupt: the service is not ready.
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

    // --- 0.4: the custom capsule ---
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
    // Its own or, without it, the Post-processing key of the same provider
    // (borrowed key, only on the official address).
    d->cloud->setApiKey(
        Services::transcriptionKey(Services::cloudProviderId(*d->settings), *d->settings, *d->secrets).key);
}

void ApplicationController::selectActiveProvider()
{
    // Local or the cloud; the cloud provider was already chosen in
    // applyLiveSettings (configureCloud).
    d->active = d->settings->provider() == QLatin1String(LocalProvider::kId)
        ? static_cast<ITranscriptionProvider *>(d->local)
        : d->cloud;
    // Left Local: the engine does not hold memory for nothing.
    if (d->active != d->local && d->local->isLoaded()) {
        d->local->unload();
    }
    d->tray->setProviderName(d->active->displayName());
    d->tray->setModelState(d->active != d->local ? QString()
                           : d->local->isLoaded() ? i18n("Model loaded")
                                                  : i18n("Model not in memory"));
    d->tray->setStatus(d->active->isConfigured() ? TrayIcon::Status::Idle
                                                 : TrayIcon::Status::Unconfigured);
}

void ApplicationController::reloadSettings()
{
    // The reparse is mandatory: this process's KConfig has the copy read at
    // startup and does not notice that the settings window wrote over it.
    d->settings->reload();
    applyLiveSettings();
    // The key is a copy like any other value, and it is the only one that
    // another process writes: the settings window writes straight to KWallet.
    // Without rereading here, the daemon keeps the one it read at startup — none,
    // on first use — and dictation reports "key not configured" while the
    // window's "Test connection", which uses the new key, says OK.
    applySecrets();
    selectActiveProvider();
    qCInfo(SURR_APP) << "settings reloaded at the request of the settings window";
}

void ApplicationController::cleanupAudio()
{
    if (d->settings->debugKeepAudio()) {
        return;
    }
    // Do not leave the user's audio behind.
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
    // A separate process on purpose: this process called
    // LayerShellQt::Shell::useLayerShell(), which turns EVERY window of its own into a
    // layer-shell surface — which would ruin a normal settings window
    // (no decoration, anchored, no taskbar entry).
    QProcess::startDetached(QCoreApplication::applicationFilePath(),
                            {QStringLiteral("--settings")});
}

void ApplicationController::openSettingsPage(const QString &page)
{
    // The test instance never opens a window on the user's desktop.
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
                        i18n("Wait for the dictation to finish before reconfiguring the permission."));
        return;
    }
    d->session->close();
    d->session->open(QString(), /*interactive=*/true);
}

void ApplicationController::configureShortcut()
{
    // The compositor decides the trigger; this opens the system screen
    // where the user changes the key.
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
        model = d->local->modelId() + (d->local->isLoaded() ? QStringLiteral(" (loaded)")
                                                            : QStringLiteral(" (idle)"));
    }
    return QStringLiteral("state=%1 service=%2 model=%3")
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
    // The model in use by the engine cannot vanish from under it (mmap).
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
    qCInfo(SURR_APP) << "installing the post-processing model" << id;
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
    // From memory first (it is the last of this session, even with the history
    // paused or off); from the history only after a restart.
    QString text = d->lastText;
    if (text.isEmpty() && d->history && d->history->isOpen()) {
        text = d->history->lastOk().finalText;
    }
    if (text.isEmpty() || d->machine->isBusy()) {
        return;
    }
    // Copy only: never paste on its own something the user did not just dictate.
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
    qCInfo(SURR_APP) << "quitting for the update" << (d->machine->isBusy() ? "after the dictation in progress" : "now");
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
        qCInfo(SURR_APP) << "update postponed: the daemon stays";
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
    // No save() here on purpose. The only place where the daemon writes
    // configuration is the tray autostart, which already syncs right away; a
    // sync on exit would only dump the in-memory copy over whatever the
    // settings window had just written.
    QCoreApplication::quit();
}

} // namespace surr
