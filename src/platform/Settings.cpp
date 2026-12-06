#include "Settings.h"

#include "SurrDebug.h"
#include "InterfaceLanguage.h"
#include "TranscriptionProfiles.h"
#include "surr_config.h"

#include <KConfig>
#include <KConfigGroup>

#include <QHash>
#include <QLocale>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace surr {

namespace {
QString autostartFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/autostart/") + QStringLiteral(SURR_APP_ID) + QStringLiteral(".desktop");
}

QString installedDesktopPath()
{
    // Looks for the installed .desktop instead of generating a new one: that
    // way the autostart and the menu describe the same application, and the
    // app_id matches the portal's.
    const QString name = QStringLiteral(SURR_APP_ID) + QStringLiteral(".desktop");
    return QStandardPaths::locate(QStandardPaths::ApplicationsLocation, name);
}
} // namespace

struct Settings::Private {
    KConfig config{QStringLiteral("surrrc")};
};

namespace {

/// Capsule style ids up to 0.9 (Portuguese), and their English ids since 0.10.
QString currentStyleId(const QString &id)
{
    static const QHash<QString, QString> legacy{
        {QStringLiteral("classica"), QStringLiteral("classic")}, {QStringLiteral("ilha"), QStringLiteral("island")},
        {QStringLiteral("onda"), QStringLiteral("wave")},        {QStringLiteral("orbe"), QStringLiteral("orb")},
        {QStringLiteral("minima"), QStringLiteral("minimal")},   {QStringLiteral("vidro"), QStringLiteral("glass")},
        {QStringLiteral("espectro"), QStringLiteral("spectrum")},
    };
    return legacy.value(id, id);
}

/// The built-in natural dictation prompt was "ditado" up to 0.9.
QString currentPromptId(const QString &id)
{
    return id == QLatin1String("ditado") ? QStringLiteral("dictation") : id;
}

/// The speech language a new install starts with: the desktop's, when it is one
/// of the three the settings page offers, otherwise automatic detection.
QString defaultSpeechLanguage()
{
    switch (QLocale::system().language()) {
    case QLocale::Portuguese: return QStringLiteral("pt");
    case QLocale::English: return QStringLiteral("en");
    case QLocale::Spanish: return QStringLiteral("es");
    default: return QString();
    }
}

/**
 * 0.10 moved the stored ids to English and made the speech language follow the
 * desktop on new installs. Runs once per surrrc, marked by App/configVersion:
 * - an existing install keeps dictating in Portuguese: "pt" was the implicit
 *   default, so it is written down before the default changes;
 * - Capsule/style and PostProcess/prompt move to the English ids;
 * - a user's edit of the natural dictation prompt moves from [Prompt.ditado]
 *   to [Prompt.dictation].
 * Idempotent, so the daemon and the window may both run it.
 */
void migrateTo010(KConfig &config)
{
    KConfigGroup app(&config, QStringLiteral("App"));
    if (app.readEntry(QStringLiteral("configVersion"), 0) >= 10) {
        return;
    }
    // The surrrc file itself, not config.groupList(): a KConfig also merges
    // kdeglobals from XDG_CONFIG_DIRS, so on a Plasma desktop the group list is
    // never empty, even before surr ever wrote anything.
    const bool existingInstall = QFile::exists(
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/surrrc"));
    if (existingInstall) {
        KConfigGroup stt(&config, QStringLiteral("Transcription"));
        if (!stt.hasKey(QStringLiteral("language"))) {
            stt.writeEntry(QStringLiteral("language"), QStringLiteral("pt"));
        }
        KConfigGroup capsule(&config, QStringLiteral("Capsule"));
        if (capsule.hasKey(QStringLiteral("style"))) {
            capsule.writeEntry(QStringLiteral("style"), currentStyleId(capsule.readEntry(QStringLiteral("style"))));
        }
        KConfigGroup post(&config, QStringLiteral("PostProcess"));
        if (post.hasKey(QStringLiteral("prompt"))) {
            post.writeEntry(QStringLiteral("prompt"), currentPromptId(post.readEntry(QStringLiteral("prompt"))));
        }
        if (config.hasGroup(QStringLiteral("Prompt.ditado"))) {
            KConfigGroup oldPrompt(&config, QStringLiteral("Prompt.ditado"));
            KConfigGroup newPrompt(&config, QStringLiteral("Prompt.dictation"));
            if (!newPrompt.exists()) {
                oldPrompt.copyTo(&newPrompt);
            }
            config.deleteGroup(QStringLiteral("Prompt.ditado"));
        }
    }
    app.writeEntry(QStringLiteral("configVersion"), 10);
    config.sync();
}

} // namespace

Settings::Settings(QObject *parent) : QObject(parent), d(new Private)
{
    migrateTo010(d->config);
}
Settings::~Settings() { delete d; }

#define SURR_GET(group, key, def) \
    KConfigGroup(&d->config, QStringLiteral(group)).readEntry(QStringLiteral(key), def)
#define SURR_SET(group, key, value)                                          \
    do {                                                                     \
        KConfigGroup g(&d->config, QStringLiteral(group));                   \
        g.writeEntry(QStringLiteral(key), value);                            \
        Q_EMIT changed();                                                    \
    } while (false)

QString Settings::provider() const { return SURR_GET("Transcription", "provider", QStringLiteral("groq")); }
void Settings::setProvider(const QString &id)
{
    // Switching from Cloud to Local stores the cloud provider that was in use.
    // Without this, anyone coming from 0.7 with no `cloudProvider` stored (the
    // default comes from `provider` itself) lost the own server when passing
    // through Local: the window reads the same value that is already on disk,
    // sees no change and writes nothing, and on the way back it fell to Groq
    // (finding from the 0.8 review).
    const QString previous = provider();
    SURR_SET("Transcription", "provider", id);
    if (id != QLatin1String("local")) {
        SURR_SET("Transcription", "cloudProvider", id);
    } else if (previous != QLatin1String("local")) {
        SURR_SET("Transcription", "cloudProvider", previous);
    }
}

QString Settings::groqModel() const
{
    return SURR_GET("Transcription", "groqModel", QStringLiteral("whisper-large-v3-turbo"));
}
void Settings::setGroqModel(const QString &m) { SURR_SET("Transcription", "groqModel", m); }

QString Settings::language() const { return SURR_GET("Transcription", "language", defaultSpeechLanguage()); }
void Settings::setLanguage(const QString &c) { SURR_SET("Transcription", "language", c); }

QString Settings::cepifyBaseUrl() const
{
    return SURR_GET("Transcription", "cepifyBaseUrl", QString());
}
void Settings::setCepifyBaseUrl(const QString &u) { SURR_SET("Transcription", "cepifyBaseUrl", u); }

QString Settings::cloudProvider() const
{
    // Without the stored key (anyone coming from 0.7), the active provider is
    // already the answer: switching to Local and back returns the own server
    // to whoever used it.
    const QString active = provider();
    if (active != QLatin1String("local")) {
        return active;
    }
    return SURR_GET("Transcription", "cloudProvider", QStringLiteral("groq"));
}
void Settings::setCloudProvider(const QString &id) { SURR_SET("Transcription", "cloudProvider", id); }

QString Settings::transcriptionModel(const QString &provider) const
{
    if (provider == QLatin1String("groq")) {
        return groqModel();
    }
    // With no stored choice, the catalog default: the screen shows the model
    // that will actually be used, and merely looking at the page does not
    // light up Apply.
    return KConfigGroup(&d->config, QStringLiteral("Transcription.") + provider)
        .readEntry(QStringLiteral("model"), TranscriptionProfiles::get(provider).defaultModel);
}
void Settings::setTranscriptionModel(const QString &provider, const QString &model)
{
    if (provider == QLatin1String("groq")) {
        setGroqModel(model);
        return;
    }
    KConfigGroup(&d->config, QStringLiteral("Transcription.") + provider).writeEntry(QStringLiteral("model"), model);
    Q_EMIT changed();
}

QString Settings::transcriptionBaseUrl(const QString &provider) const
{
    if (provider == QLatin1String("cepify")) {
        return cepifyBaseUrl();
    }
    return KConfigGroup(&d->config, QStringLiteral("Transcription.") + provider).readEntry(QStringLiteral("baseUrl"), QString());
}
void Settings::setTranscriptionBaseUrl(const QString &provider, const QString &url)
{
    if (provider == QLatin1String("cepify")) {
        setCepifyBaseUrl(url);
        return;
    }
    KConfigGroup(&d->config, QStringLiteral("Transcription.") + provider).writeEntry(QStringLiteral("baseUrl"), url);
    Q_EMIT changed();
}

QString Settings::hotwords() const { return SURR_GET("Transcription", "hotwords", QString()); }
void Settings::setHotwords(const QString &v) { SURR_SET("Transcription", "hotwords", v); }
QString Settings::replacements() const { return SURR_GET("Transcription", "replacements", QString()); }
void Settings::setReplacements(const QString &v) { SURR_SET("Transcription", "replacements", v); }

QString Settings::inputDeviceId() const { return SURR_GET("Audio", "inputDevice", QString()); }
void Settings::setInputDeviceId(const QString &id) { SURR_SET("Audio", "inputDevice", id); }

int Settings::minimumHoldMs() const { return SURR_GET("Audio", "minimumHoldMs", 450); }
void Settings::setMinimumHoldMs(int ms) { SURR_SET("Audio", "minimumHoldMs", ms); }

int Settings::maximumSeconds() const { return SURR_GET("Audio", "maximumSeconds", 300); }
void Settings::setMaximumSeconds(int s) { SURR_SET("Audio", "maximumSeconds", s); }

QString Settings::preferredTrigger() const
{
    return SURR_GET("Shortcut", "preferredTrigger", QStringLiteral("Pause"));
}
void Settings::setPreferredTrigger(const QString &t) { SURR_SET("Shortcut", "preferredTrigger", t); }

bool Settings::autoPaste() const { return SURR_GET("Delivery", "autoPaste", true); }
void Settings::setAutoPaste(bool e) { SURR_SET("Delivery", "autoPaste", e); }

bool Settings::terminalPasteMode() const { return SURR_GET("Delivery", "terminalPaste", false); }
void Settings::setTerminalPasteMode(bool e) { SURR_SET("Delivery", "terminalPaste", e); }

int Settings::pasteDelayMs() const { return SURR_GET("Delivery", "pasteDelayMs", 90); }
void Settings::setPasteDelayMs(int ms) { SURR_SET("Delivery", "pasteDelayMs", ms); }

bool Settings::onboardingDone() const { return SURR_GET("App", "onboardingDone", false); }
void Settings::setOnboardingDone(bool v) { SURR_SET("App", "onboardingDone", v); }

bool Settings::debugKeepAudio() const { return SURR_GET("App", "debugKeepAudio", false); }
void Settings::setDebugKeepAudio(bool v) { SURR_SET("App", "debugKeepAudio", v); }

QString Settings::interfaceLanguage() const
{
    return InterfaceLanguage::normalized(SURR_GET("App", "interfaceLanguage", QString::fromUtf16(InterfaceLanguage::System)));
}
void Settings::setInterfaceLanguage(const QString &c) { SURR_SET("App", "interfaceLanguage", InterfaceLanguage::normalized(c)); }


// --- 0.2 (Appendix F.1 of the plan) ---
QString Settings::localModel() const { return SURR_GET("Local", "model", QStringLiteral("whisper-large-v3-turbo-q8_0")); }
void Settings::setLocalModel(const QString &v) { SURR_SET("Local", "model", v); }
QString Settings::localAccelerator() const { return SURR_GET("Local", "accelerator", QStringLiteral("auto")); }
void Settings::setLocalAccelerator(const QString &v) { SURR_SET("Local", "accelerator", v); }
QString Settings::localGpuDevice() const { return SURR_GET("Local", "gpuDevice", QString()); }
void Settings::setLocalGpuDevice(const QString &v) { SURR_SET("Local", "gpuDevice", v); }
int Settings::localThreads() const { return SURR_GET("Local", "threads", 0); }
void Settings::setLocalThreads(int v) { SURR_SET("Local", "threads", v); }
int Settings::localUnloadMinutes() const { return SURR_GET("Local", "unloadMinutes", 5); }
void Settings::setLocalUnloadMinutes(int v) { SURR_SET("Local", "unloadMinutes", v); }
bool Settings::vadEnabled() const { return SURR_GET("Vad", "enabled", true); }
void Settings::setVadEnabled(bool v) { SURR_SET("Vad", "enabled", v); }
double Settings::vadThreshold() const { return SURR_GET("Vad", "threshold", 0.30); }
void Settings::setVadThreshold(double v) { SURR_SET("Vad", "threshold", v); }
int Settings::vadPaddingMs() const { return SURR_GET("Vad", "paddingMs", 300); }
void Settings::setVadPaddingMs(int v) { SURR_SET("Vad", "paddingMs", v); }
int Settings::vadMinSpeechMs() const { return SURR_GET("Vad", "minSpeechMs", 250); }
void Settings::setVadMinSpeechMs(int v) { SURR_SET("Vad", "minSpeechMs", v); }
QString Settings::shortcutMode() const { return SURR_GET("Shortcut", "mode", QStringLiteral("hold")); }
void Settings::setShortcutMode(const QString &v) { SURR_SET("Shortcut", "mode", v); }
int Settings::hybridTapMs() const { return SURR_GET("Shortcut", "hybridTapMs", 300); }
void Settings::setHybridTapMs(int v) { SURR_SET("Shortcut", "hybridTapMs", v); }
bool Settings::postProcessShortcutEnabled() const { return SURR_GET("Shortcut", "postProcessShortcutEnabled", false); }
void Settings::setPostProcessShortcutEnabled(bool v) { SURR_SET("Shortcut", "postProcessShortcutEnabled", v); }
bool Settings::cancelShortcutEnabled() const { return SURR_GET("Shortcut", "cancelShortcutEnabled", false); }
void Settings::setCancelShortcutEnabled(bool v) { SURR_SET("Shortcut", "cancelShortcutEnabled", v); }
bool Settings::historyEnabled() const { return SURR_GET("History", "enabled", true); }
void Settings::setHistoryEnabled(bool v) { SURR_SET("History", "enabled", v); }
bool Settings::historyKeepAudio() const { return SURR_GET("History", "keepAudio", true); }
void Settings::setHistoryKeepAudio(bool v) { SURR_SET("History", "keepAudio", v); }
bool Settings::historyPaused() const { return SURR_GET("History", "paused", false); }
void Settings::setHistoryPaused(bool v) { SURR_SET("History", "paused", v); }
int Settings::historyTextRetentionDays() const { return SURR_GET("History", "textRetentionDays", 365); }
void Settings::setHistoryTextRetentionDays(int v) { SURR_SET("History", "textRetentionDays", v); }
int Settings::historyAudioRetentionDays() const { return SURR_GET("History", "audioRetentionDays", 30); }
void Settings::setHistoryAudioRetentionDays(int v) { SURR_SET("History", "audioRetentionDays", v); }
int Settings::historyAudioMaxMb() const { return SURR_GET("History", "audioMaxMb", 1024); }
void Settings::setHistoryAudioMaxMb(int v) { SURR_SET("History", "audioMaxMb", v); }
QString Settings::customWords() const { return SURR_GET("Text", "customWords", QString()); }
void Settings::setCustomWords(const QString &v) { SURR_SET("Text", "customWords", v); }
double Settings::customWordsThreshold() const { return SURR_GET("Text", "customWordsThreshold", 0.18); }
void Settings::setCustomWordsThreshold(double v) { SURR_SET("Text", "customWordsThreshold", v); }
bool Settings::fillerRemoval() const { return SURR_GET("Text", "fillerRemoval", false); }
void Settings::setFillerRemoval(bool v) { SURR_SET("Text", "fillerRemoval", v); }
bool Settings::trailingSpace() const { return SURR_GET("Text", "trailingSpace", false); }
void Settings::setTrailingSpace(bool v) { SURR_SET("Text", "trailingSpace", v); }
bool Settings::hookEnabled() const { return SURR_GET("Text", "hookEnabled", false); }
void Settings::setHookEnabled(bool v) { SURR_SET("Text", "hookEnabled", v); }
QString Settings::hookPath() const { return SURR_GET("Text", "hookPath", QString()); }
void Settings::setHookPath(const QString &v) { SURR_SET("Text", "hookPath", v); }
bool Settings::postProcessEnabled() const { return SURR_GET("PostProcess", "enabled", false); }
void Settings::setPostProcessEnabled(bool v) { SURR_SET("PostProcess", "enabled", v); }
bool Settings::postProcessAlways() const { return SURR_GET("PostProcess", "always", false); }
void Settings::setPostProcessAlways(bool v) { SURR_SET("PostProcess", "always", v); }
QString Settings::postProcessProvider() const { return SURR_GET("PostProcess", "provider", QString()); }
void Settings::setPostProcessProvider(const QString &v) { SURR_SET("PostProcess", "provider", v); }
QString Settings::postProcessPrompt() const
{
    return currentPromptId(SURR_GET("PostProcess", "prompt", QStringLiteral("dictation")));
}
void Settings::setPostProcessPrompt(const QString &v) { SURR_SET("PostProcess", "prompt", v); }
int Settings::postProcessTimeoutSeconds() const { return SURR_GET("PostProcess", "timeoutSeconds", 30); }
void Settings::setPostProcessTimeoutSeconds(int v) { SURR_SET("PostProcess", "timeoutSeconds", v); }
double Settings::postProcessMinLengthRatio() const { return SURR_GET("PostProcess", "minLengthRatio", 0.3); }
void Settings::setPostProcessMinLengthRatio(double v) { SURR_SET("PostProcess", "minLengthRatio", v); }
double Settings::postProcessMaxLengthRatio() const { return SURR_GET("PostProcess", "maxLengthRatio", 3.0); }
void Settings::setPostProcessMaxLengthRatio(double v) { SURR_SET("PostProcess", "maxLengthRatio", v); }
bool Settings::soundsEnabled() const { return SURR_GET("Feedback", "soundsEnabled", false); }
void Settings::setSoundsEnabled(bool v) { SURR_SET("Feedback", "soundsEnabled", v); }
QString Settings::soundOutputDevice() const { return SURR_GET("Feedback", "outputDevice", QString()); }
void Settings::setSoundOutputDevice(const QString &v) { SURR_SET("Feedback", "outputDevice", v); }
double Settings::soundVolume() const { return SURR_GET("Feedback", "volume", 0.6); }
void Settings::setSoundVolume(double v) { SURR_SET("Feedback", "volume", v); }
// Capsule defaults: exactly the one from before 0.4 (Classic, red, the same
// size and in the same place).
QString Settings::capsuleStyle() const
{
    return currentStyleId(SURR_GET("Capsule", "style", QStringLiteral("classic")));
}
void Settings::setCapsuleStyle(const QString &v) { SURR_SET("Capsule", "style", v); }
QString Settings::capsuleColor() const { return SURR_GET("Capsule", "color", QString()); }
void Settings::setCapsuleColor(const QString &v) { SURR_SET("Capsule", "color", v); }
QString Settings::capsuleSize() const { return SURR_GET("Capsule", "size", QStringLiteral("medium")); }
void Settings::setCapsuleSize(const QString &v) { SURR_SET("Capsule", "size", v); }
QString Settings::capsulePosition() const { return SURR_GET("Capsule", "position", QStringLiteral("bottom")); }
void Settings::setCapsulePosition(const QString &v) { SURR_SET("Capsule", "position", v); }
// Default: follows the system theme. Up to 0.5 the capsule was always dark; on
// the dark theme (that of whoever was already using it), "auto" gives the same
// capsule as before.
QString Settings::capsuleTheme() const { return SURR_GET("Capsule", "theme", QStringLiteral("auto")); }
void Settings::setCapsuleTheme(const QString &v) { SURR_SET("Capsule", "theme", v); }

// Update (0.9): on by default, as Daniel asked ("an option in the settings to
// turn it off"). When off, no connection goes out.
bool Settings::updateCheckAutomatically() const { return SURR_GET("Updates", "checkAutomatically", true); }
void Settings::setUpdateCheckAutomatically(bool v) { SURR_SET("Updates", "checkAutomatically", v); }
QString Settings::updateSkippedVersion() const { return SURR_GET("Updates", "skippedVersion", QString()); }
void Settings::setUpdateSkippedVersion(const QString &v) { SURR_SET("Updates", "skippedVersion", v); }
QString Settings::updateNotifiedVersion() const { return SURR_GET("Updates", "notifiedVersion", QString()); }
void Settings::setUpdateNotifiedVersion(const QString &v) { SURR_SET("Updates", "notifiedVersion", v); }
QDateTime Settings::updateNotifiedAt() const { return SURR_GET("Updates", "notifiedAt", QDateTime()); }
void Settings::setUpdateNotifiedAt(const QDateTime &v) { SURR_SET("Updates", "notifiedAt", v); }

QString Settings::postProcessBaseUrl(const QString &provider) const
{
    return KConfigGroup(&d->config, QStringLiteral("PostProcess.") + provider).readEntry(QStringLiteral("baseUrl"), QString());
}
void Settings::setPostProcessBaseUrl(const QString &provider, const QString &url)
{
    KConfigGroup(&d->config, QStringLiteral("PostProcess.") + provider).writeEntry(QStringLiteral("baseUrl"), url);
    Q_EMIT changed();
}
QString Settings::postProcessModel(const QString &provider) const
{
    return KConfigGroup(&d->config, QStringLiteral("PostProcess.") + provider).readEntry(QStringLiteral("model"), QString());
}
void Settings::setPostProcessModel(const QString &provider, const QString &model)
{
    KConfigGroup(&d->config, QStringLiteral("PostProcess.") + provider).writeEntry(QStringLiteral("model"), model);
    Q_EMIT changed();
}
QStringList Settings::userPromptIds() const
{
    QStringList ids;
    const QStringList groups = d->config.groupList();
    for (const QString &g : groups) {
        if (g.startsWith(QLatin1String("Prompt."))) {
            ids << g.mid(7);
        }
    }
    return ids;
}
QString Settings::userPromptName(const QString &id) const
{
    return KConfigGroup(&d->config, QStringLiteral("Prompt.") + id).readEntry(QStringLiteral("name"), QString());
}
QString Settings::userPromptText(const QString &id) const
{
    return KConfigGroup(&d->config, QStringLiteral("Prompt.") + id).readEntry(QStringLiteral("text"), QString());
}
void Settings::setUserPrompt(const QString &id, const QString &name, const QString &text)
{
    KConfigGroup g(&d->config, QStringLiteral("Prompt.") + id);
    g.writeEntry(QStringLiteral("name"), name);
    g.writeEntry(QStringLiteral("text"), text);
    Q_EMIT changed();
}
void Settings::removeUserPrompt(const QString &id)
{
    d->config.deleteGroup(QStringLiteral("Prompt.") + id);
    Q_EMIT changed();
}

#undef SURR_GET
#undef SURR_SET

bool Settings::autostart() const { return QFile::exists(autostartFilePath()); }

void Settings::setAutostart(bool enabled)
{
    const QString target = autostartFilePath();
    if (!enabled) {
        QFile::remove(target);
        return;
    }

    QDir().mkpath(QFileInfo(target).absolutePath());
    QFile::remove(target);

    // Standard XDG mechanism - no hacks in .bashrc/.profile.
    const QString source = installedDesktopPath();
    if (!source.isEmpty() && QFile::copy(source, target)) {
        qCInfo(SURR_APP) << "autostart enabled from" << source;
        return;
    }
    qCWarning(SURR_APP) << "could not enable autostart: .desktop not found";
}

void Settings::save() { d->config.sync(); }

void Settings::reload()
{
    d->config.reparseConfiguration();
    Q_EMIT changed();
}

} // namespace surr
