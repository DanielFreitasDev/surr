#pragma once

#include <QObject>
#include <QString>

namespace surr {

struct TextContext;
struct PostProcessConfig;

/**
 * Wires all the pieces together. It implements no policy of its own: the state
 * machine decides, and this object executes and reports.
 *
 * Rule that runs through the whole file: **no nested event loop on the main
 * thread**. Every portal call is asynchronous, and that is what guarantees that
 * `Activated` and `Deactivated` arrive in the order in which they happened.
 *
 * Exported on the bus at `/Control` (`br.com.cepify.Surr.Control`). The 0.2
 * methods and signals follow Appendix F.3 of the plan; **no signal carries
 * dictated text** — whoever needs the text reads the history.
 */
class ApplicationController : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "br.com.cepify.Surr.Control")
public:
    struct Options {
        /// Test instance: another name on the bus, a key store in a file, no
        /// tray. Empty = the real daemon.
        QString instance;
        /// No portal: no shortcut, no paste session, no app-id registration.
        /// Only makes sense with `instance`.
        bool noPortal = false;
    };

    explicit ApplicationController(const Options &options, QObject *parent = nullptr);
    explicit ApplicationController(QObject *parent = nullptr);
    ~ApplicationController() override;

    /// Brings everything up. Returns false if something essential is missing.
    bool start();

public Q_SLOTS:
    void openSettings();
    /// The Settings opened straight on a page (`historico`, `arquivo`).
    void openSettingsPage(const QString &page);
    void shutdown();

    // Exposed on the bus for the `--settings` process, which cannot keep the
    // portal session: it would die along with that window.
    Q_SCRIPTABLE void authorizePaste();
    Q_SCRIPTABLE void configureShortcut();
    Q_SCRIPTABLE QString triggerDescription() const;
    /// Rereads the `surrrc` and passes the values on to the pieces already built.
    ///
    /// Called by the `--settings` process when the user clicks Apply or OK.
    /// Without it the change would only take effect on the next boot: this
    /// process's KConfig does not notice that another one wrote the file.
    Q_SCRIPTABLE void reloadSettings();

    // --- 0.2: external control (command line, scripts, KDE shortcut) ---
    Q_SCRIPTABLE void startDictation(bool postProcess);
    Q_SCRIPTABLE void stopDictation();
    Q_SCRIPTABLE void toggleDictation(bool postProcess);
    Q_SCRIPTABLE void cancelDictation();
    /// One line: state, active service and local model (loaded or idle).
    Q_SCRIPTABLE QString status() const;

    // --- 0.2: local models (the daemon does the downloading, so the download
    // survives the window being closed) ---
    Q_SCRIPTABLE void downloadModel(const QString &id);
    Q_SCRIPTABLE void cancelModelDownload(const QString &id);
    Q_SCRIPTABLE void deleteModel(const QString &id);
    /// JSON: `{"<id>": "<absent|downloading|verifying|ready|corrupt>", ...}`.
    Q_SCRIPTABLE QString modelStates() const;

    // --- 0.6: the surr post-processing model (the daemon downloads it and
    // installs it in the Ollama at @p ollamaUrl, the address of the window's draft) ---
    Q_SCRIPTABLE void installPostProcessModel(const QString &id, const QString &ollamaUrl);
    Q_SCRIPTABLE void cancelPostProcessModel(const QString &id);
    /// JSON: `{"<id>": {"state": "<idle|checking|downloading|sending|creating|done|failed>",
    /// "message": "..."}}`.
    Q_SCRIPTABLE QString postProcessModelStates() const;

    // --- 0.2: history ---
    Q_SCRIPTABLE void setHistoryPaused(bool paused);
    Q_SCRIPTABLE void copyLastTranscription();

    // --- 0.9: update ---
    /// The version of this process ("0.9.0").
    Q_SCRIPTABLE QString version() const;
    /// JSON: `{"version": "...", "ready": bool, "shortcut": "pending|bound|failed|off"}`.
    /// The update supervisor only confirms the new version with `ready` and a
    /// shortcut that has not failed.
    Q_SCRIPTABLE QString health() const;
    Q_SCRIPTABLE void checkForUpdates();
    /// Stable JSON from the `UpdateManager` (state, available, canInstall…).
    Q_SCRIPTABLE QString updateStatus() const;
    Q_SCRIPTABLE void installUpdate();
    Q_SCRIPTABLE void skipUpdate();
    /// Called by the update supervisor: quits as soon as the dictation in
    /// progress ends (or right away, if there is none), through the same path
    /// as "Quit".
    Q_SCRIPTABLE void quitForUpdate();
    /// The supervisor gave up waiting: the quit request is dropped. False if
    /// the daemon is already quitting.
    Q_SCRIPTABLE bool cancelQuitForUpdate();

Q_SIGNALS:
    /// Cycle state, in stable text (`idle`, `recording`, `analyzing`,
    /// `transcribing`, `refining`, `delivering`).
    Q_SCRIPTABLE void stateChanged(const QString &state);
    /// End of a cycle: `delivered`, `copied`, `no_speech`, `too_short`,
    /// `cancelled` or `failed`. No text.
    Q_SCRIPTABLE void cycleFinished(qulonglong runId, const QString &result);
    Q_SCRIPTABLE void modelDownloadProgress(const QString &id, qlonglong received, qlonglong total);
    Q_SCRIPTABLE void modelStateChanged(const QString &id, const QString &state);
    /// Bytes of the step in progress: the download and, afterwards, the upload to Ollama.
    Q_SCRIPTABLE void postProcessModelProgress(const QString &id, qlonglong done, qlonglong total);
    Q_SCRIPTABLE void postProcessModelStateChanged(const QString &id, const QString &state, const QString &message);
    Q_SCRIPTABLE void historyChanged();
    /// 0.9: the update state changed (the same JSON as `updateStatus`).
    Q_SCRIPTABLE void updateStatusChanged(const QString &json);

private:
    /// Removes the cycle's temporary WAV, except in debug mode.
    void cleanupAudio();
    /// Pushes to the pieces the values they keep as a copy. Used at startup
    /// and in reloadSettings, so the two paths do not diverge.
    void applyLiveSettings();
    /// The same for the credentials: the provider keeps the key as a copy, and
    /// whoever writes it is the `--settings` process. It also applies to both
    /// paths.
    void applySecrets();
    /// Picks the active provider from what is configured and updates the tray.
    void selectActiveProvider();
    void wireMachine();
    void wireProviders();
    void wirePortal();
    void wireModels();
    void finishCycle(quint64 runId, const QString &result);
    /// The history is on, open, writable and not paused.
    bool historyActive() const;
    /// The context of the text stages, read from the surrrc on every cycle.
    TextContext textContext() const;
    /// The post-processing configuration, with the key read from KWallet now.
    PostProcessConfig postProcessConfig() const;
    /// Records the current cycle in the history (once per cycle): `ok` before
    /// delivery, `failed` and `no_speech` with the audio. Never takes dictation down.
    void record(const QString &status, const QString &finalText);

    struct Private;
    Private *d;
};

} // namespace surr
