#pragma once

#include <QDBusPendingCall>
#include <QObject>
#include <QStringList>

class QQuickView;
class KWindowShadow;

namespace surr {

class Settings;
class SecretStore;
class ModelsBackend;
class HistoryModel;
class FileBackend;
class PostProcessBackend;
class TranscriptionBackend;

/**
 * Object exposed to the settings QML.
 *
 * It runs in the `--settings` process, which does **not** enable the
 * layer-shell — so here the window is a normal window, with decoration and a
 * taskbar entry.
 */
class SettingsBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString provider READ provider WRITE setProvider NOTIFY changed)
    Q_PROPERTY(QString groqModel READ groqModel WRITE setGroqModel NOTIFY changed)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    Q_PROPERTY(QString cepifyBaseUrl READ cepifyBaseUrl WRITE setCepifyBaseUrl NOTIFY changed)
    Q_PROPERTY(QString hotwords READ hotwords WRITE setHotwords NOTIFY changed)
    Q_PROPERTY(QString replacements READ replacements WRITE setReplacements NOTIFY changed)
    Q_PROPERTY(QString inputDeviceId READ inputDeviceId WRITE setInputDeviceId NOTIFY changed)
    Q_PROPERTY(bool autoPaste READ autoPaste WRITE setAutoPaste NOTIFY changed)
    Q_PROPERTY(bool terminalPaste READ terminalPaste WRITE setTerminalPaste NOTIFY changed)
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY changed)
    Q_PROPERTY(bool debugKeepAudio READ debugKeepAudio WRITE setDebugKeepAudio NOTIFY changed)
    Q_PROPERTY(QString interfaceLanguage READ interfaceLanguage WRITE setInterfaceLanguage NOTIFY changed)
    Q_PROPERTY(int minimumHoldMs READ minimumHoldMs WRITE setMinimumHoldMs NOTIFY changed)
    Q_PROPERTY(bool hasGroqKey READ hasGroqKey NOTIFY secretsChanged)
    Q_PROPERTY(bool hasCepifyKey READ hasCepifyKey NOTIFY secretsChanged)
    Q_PROPERTY(bool groqKeyFromEnvironment READ groqKeyFromEnvironment CONSTANT)
    Q_PROPERTY(bool walletAvailable READ walletAvailable NOTIFY secretsChanged)
    Q_PROPERTY(QStringList inputDevices READ inputDevices CONSTANT)
    Q_PROPERTY(QStringList inputDeviceIds READ inputDeviceIds CONSTANT)
    Q_PROPERTY(QStringList outputDevices READ outputDevices CONSTANT)
    Q_PROPERTY(QStringList outputDeviceIds READ outputDeviceIds CONSTANT)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    /// True when the draft differs from what is saved. It is what lights up
    /// the Apply button — and what turns it off by itself when the value goes
    /// back to the original, which is the point of bumping a control by
    /// accident.
    Q_PROPERTY(bool dirty READ isDirty NOTIFY dirtyChanged)
    /// Changes on every edit of the generic draft: QML bindings with
    /// `backend.v(key, backend.revision)` re-evaluate through it.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString version READ version CONSTANT)
    /// The shortcut the portal actually registered ("Pause", "Ctrl+Alt+D"),
    /// asked from the daemon. Empty while there is no answer or no daemon.
    Q_PROPERTY(QString shortcutText READ shortcutText NOTIFY shortcutTextChanged)
    /// 0.9: the update state, from the daemon (the JSON of
    /// `/Control.updateStatus`, as a map). Empty without a daemon.
    Q_PROPERTY(QVariantMap updateStatus READ updateStatus NOTIFY updateStatusChanged)

public:
    explicit SettingsBackend(QObject *parent = nullptr);
    ~SettingsBackend() override;

    QString provider() const;
    void setProvider(const QString &value);
    QString groqModel() const;
    void setGroqModel(const QString &value);
    QString language() const;
    void setLanguage(const QString &value);
    QString cepifyBaseUrl() const;
    void setCepifyBaseUrl(const QString &value);
    QString hotwords() const;
    void setHotwords(const QString &value);
    QString replacements() const;
    void setReplacements(const QString &value);
    QString inputDeviceId() const;
    void setInputDeviceId(const QString &value);
    bool autoPaste() const;
    void setAutoPaste(bool value);
    bool terminalPaste() const;
    void setTerminalPaste(bool value);
    bool autostart() const;
    void setAutostart(bool value);
    bool debugKeepAudio() const;
    void setDebugKeepAudio(bool value);
    QString interfaceLanguage() const;
    void setInterfaceLanguage(const QString &value);
    int minimumHoldMs() const;
    void setMinimumHoldMs(int value);

    bool hasGroqKey() const;
    bool hasCepifyKey() const;
    static bool groqKeyFromEnvironment();
    bool walletAvailable() const;
    QStringList inputDevices() const;
    QStringList inputDeviceIds() const;
    QStringList outputDevices() const;
    QStringList outputDeviceIds() const;
    QString statusMessage() const;
    bool isDirty() const;
    int revision() const;
    QString version() const;
    QString shortcutText() const;

    /**
     * Generic draft of the 0.2 keys (Appendix F.1), by "Group/key".
     * Same model as the 0.1.0 ones: QML writes here, Apply saves.
     * It also accepts "PostProcess.<provider>/baseUrl" and ".../model".
     */
    Q_INVOKABLE QVariant v(const QString &key, int revision = 0) const;
    Q_INVOKABLE void setV(const QString &key, const QVariant &value);

    Q_INVOKABLE void setGroqKey(const QString &key);
    Q_INVOKABLE void clearGroqKey();
    Q_INVOKABLE void setCepifyKey(const QString &key);
    Q_INVOKABLE void clearCepifyKey();
    /// Imports the plain-text key left by the previous application.
    Q_INVOKABLE bool importLegacyKey();
    Q_INVOKABLE bool legacyKeyAvailable() const;
    /// Asks the daemon to open the portal authorization dialog.
    Q_INVOKABLE void authorizePaste();
    /// Opens the system screen to change the shortcut.
    Q_INVOKABLE void configureShortcut();
    /// Asks the daemon, without blocking, which shortcut is registered.
    Q_INVOKABLE void refreshShortcut();
    /// Saves the draft, syncs the file and notifies the daemon (Apply button).
    Q_INVOKABLE void apply();
    /// Same as apply, and closes the window when the daemon confirms (OK button).
    Q_INVOKABLE void applyAndClose();
    Q_INVOKABLE void testProvider();
    /// Text stages with the current draft (Vocabulary page).
    Q_INVOKABLE QString testPhrase(const QString &text) const;
    /// A message in the status bar.
    Q_INVOKABLE void showStatus(const QString &message);
    /// 0.9: requests to the daemon, which is the one that checks, downloads
    /// and hands over to the supervisor (the download survives the window
    /// being closed).
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void installUpdate();
    Q_INVOKABLE void skipUpdate();
    QVariantMap updateStatus() const;
    /// Shows the real capsule, on screen, with the draft's appearance
    /// (Capsule page). It runs `surr --preview` in another process: only that
    /// one can enable the layer-shell. One preview at a time; closing the
    /// window does not cut it.
    Q_INVOKABLE void previewCapsule(const QString &style, const QString &color, const QString &size,
                                    const QString &position, const QString &theme);

    // For the window's other backends (C++ only).
    Settings *settingsStore() const;
    SecretStore *secretStore() const;
    /// Notifies the daemon that a credential changed (LLM keys, prompts).
    void notifyChanged(const QString &message);

Q_SIGNALS:
    void changed();
    void secretsChanged();
    void statusChanged();
    void dirtyChanged();
    void shortcutTextChanged();
    void updateStatusChanged();

private Q_SLOTS:
    /// The daemon's reply to refreshShortcut (and the entry point of the
    /// snapshot tool, which does not talk to the daemon).
    void setShortcutText(const QString &text);
    /// The update state as JSON: from the daemon's signal, from the reply to
    /// the initial request and from the snapshot tool.
    void setUpdateStatus(const QString &json);

private:
    void setStatus(const QString &message);
    /// Pushes the draft to `Settings` and syncs the file.
    void applyDraft();
    /// Asks the daemon to re-read the `surrrc`. Without this, what was applied
    /// would only take effect at the next boot: its KConfig does not notice
    /// the write.
    QDBusPendingCall notifyDaemon();
    /// Common closing for anything that touches a credential: status, notice
    /// to QML and notice to the daemon.
    void secretChanged(const QString &message);
    /// Asks for the update state (on opening and when the daemon comes back).
    void refreshUpdateStatus();
    /// Call to a `/Control` method with no reply.
    void callDaemon(const QString &method);

    struct Private;
    Private *d;
};

/// The window itself: a QQuickView with the QML interface.
class SettingsWindow : public QObject
{
    Q_OBJECT
public:
    /// @p initialPage is the name of a page (`transcription`, `history`…; the 0.9 ids still work).
    explicit SettingsWindow(QObject *parent = nullptr, const QString &initialPage = QString());
    ~SettingsWindow() override;
    void show();
    /// For the snapshot tool.
    QQuickView *view() const { return m_view; }

private Q_SLOTS:
    /// Turns the compositor blur behind the sidebar on (or off).
    void updateBlur();
    /// Shadow of the frameless window: disappears when maximized and is
    /// rebuilt when the theme or the screen scale changes.
    void updateShadow();

private:
    QQuickView *m_view = nullptr;
    KWindowShadow *m_shadow = nullptr;
    /// Theme and scale the shadow tiles were made with.
    bool m_shadowDark = false;
    qreal m_shadowDpr = 0;
    SettingsBackend *m_backend = nullptr;
    ModelsBackend *m_models = nullptr;
    HistoryModel *m_history = nullptr;
    FileBackend *m_file = nullptr;
    PostProcessBackend *m_post = nullptr;
    TranscriptionBackend *m_stt = nullptr;
};

} // namespace surr
