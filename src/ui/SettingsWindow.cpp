#include "SettingsWindow.h"

#include "InterfaceLanguage.h"

#include "AudioRecorder.h"
#include "CloudProvider.h"
#include "ProxyResolver.h"
#include "SecretStore.h"
#include "Services.h"
#include "Settings.h"
#include "SurrDebug.h"
#include "TranscriptionProfiles.h"
#include "WindowShadow.h"
#include "surr_config.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QPointer>
#include <QProcess>

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KWindowEffects>
#include <KWindowShadow>
#include <QDir>
#include <QPainterPath>
#include <QQmlProperty>
#include <QQuickItem>
#include <QRegion>
#include <QSurfaceFormat>
#include <QTemporaryFile>

#include <functional>

#include "WavWriter.h"
#include "TextPipeline.h"
#include "PagesBackend.h"

#include <QAudioDevice>
#include <QMediaDevices>

namespace surr {

namespace {
/// The 0.2 keys that the window edits through the generic draft. Each one has
/// the typed getter and setter of `Settings`: QML never writes to KConfig by a
/// loose name, and a wrong name here does not compile.
struct GenericField {
    QString key;
    std::function<QVariant(const Settings &)> get;
    std::function<void(Settings &, const QVariant &)> set;
};
const QList<GenericField> &genericFields()
{
    static const QList<GenericField> fields{
    {QStringLiteral("Transcription/cloudProvider"), [](const Settings &s) { return QVariant(s.cloudProvider()); }, [](Settings &s, const QVariant &v) { s.setCloudProvider(v.toString()); }},
    {QStringLiteral("Local/model"), [](const Settings &s) { return QVariant(s.localModel()); }, [](Settings &s, const QVariant &v) { s.setLocalModel(v.toString()); }},
    {QStringLiteral("Local/accelerator"), [](const Settings &s) { return QVariant(s.localAccelerator()); }, [](Settings &s, const QVariant &v) { s.setLocalAccelerator(v.toString()); }},
    {QStringLiteral("Local/gpuDevice"), [](const Settings &s) { return QVariant(s.localGpuDevice()); }, [](Settings &s, const QVariant &v) { s.setLocalGpuDevice(v.toString()); }},
    {QStringLiteral("Local/threads"), [](const Settings &s) { return QVariant(s.localThreads()); }, [](Settings &s, const QVariant &v) { s.setLocalThreads(v.toInt()); }},
    {QStringLiteral("Local/unloadMinutes"), [](const Settings &s) { return QVariant(s.localUnloadMinutes()); }, [](Settings &s, const QVariant &v) { s.setLocalUnloadMinutes(v.toInt()); }},
    {QStringLiteral("Vad/enabled"), [](const Settings &s) { return QVariant(s.vadEnabled()); }, [](Settings &s, const QVariant &v) { s.setVadEnabled(v.toBool()); }},
    {QStringLiteral("Vad/threshold"), [](const Settings &s) { return QVariant(s.vadThreshold()); }, [](Settings &s, const QVariant &v) { s.setVadThreshold(v.toDouble()); }},
    {QStringLiteral("Vad/paddingMs"), [](const Settings &s) { return QVariant(s.vadPaddingMs()); }, [](Settings &s, const QVariant &v) { s.setVadPaddingMs(v.toInt()); }},
    {QStringLiteral("Vad/minSpeechMs"), [](const Settings &s) { return QVariant(s.vadMinSpeechMs()); }, [](Settings &s, const QVariant &v) { s.setVadMinSpeechMs(v.toInt()); }},
    {QStringLiteral("Shortcut/mode"), [](const Settings &s) { return QVariant(s.shortcutMode()); }, [](Settings &s, const QVariant &v) { s.setShortcutMode(v.toString()); }},
    {QStringLiteral("Shortcut/hybridTapMs"), [](const Settings &s) { return QVariant(s.hybridTapMs()); }, [](Settings &s, const QVariant &v) { s.setHybridTapMs(v.toInt()); }},
    {QStringLiteral("Shortcut/postProcessShortcutEnabled"), [](const Settings &s) { return QVariant(s.postProcessShortcutEnabled()); }, [](Settings &s, const QVariant &v) { s.setPostProcessShortcutEnabled(v.toBool()); }},
    {QStringLiteral("Shortcut/cancelShortcutEnabled"), [](const Settings &s) { return QVariant(s.cancelShortcutEnabled()); }, [](Settings &s, const QVariant &v) { s.setCancelShortcutEnabled(v.toBool()); }},
    {QStringLiteral("History/enabled"), [](const Settings &s) { return QVariant(s.historyEnabled()); }, [](Settings &s, const QVariant &v) { s.setHistoryEnabled(v.toBool()); }},
    {QStringLiteral("History/keepAudio"), [](const Settings &s) { return QVariant(s.historyKeepAudio()); }, [](Settings &s, const QVariant &v) { s.setHistoryKeepAudio(v.toBool()); }},
    {QStringLiteral("History/paused"), [](const Settings &s) { return QVariant(s.historyPaused()); }, [](Settings &s, const QVariant &v) { s.setHistoryPaused(v.toBool()); }},
    {QStringLiteral("History/textRetentionDays"), [](const Settings &s) { return QVariant(s.historyTextRetentionDays()); }, [](Settings &s, const QVariant &v) { s.setHistoryTextRetentionDays(v.toInt()); }},
    {QStringLiteral("History/audioRetentionDays"), [](const Settings &s) { return QVariant(s.historyAudioRetentionDays()); }, [](Settings &s, const QVariant &v) { s.setHistoryAudioRetentionDays(v.toInt()); }},
    {QStringLiteral("History/audioMaxMb"), [](const Settings &s) { return QVariant(s.historyAudioMaxMb()); }, [](Settings &s, const QVariant &v) { s.setHistoryAudioMaxMb(v.toInt()); }},
    {QStringLiteral("Text/customWords"), [](const Settings &s) { return QVariant(s.customWords()); }, [](Settings &s, const QVariant &v) { s.setCustomWords(v.toString()); }},
    {QStringLiteral("Text/customWordsThreshold"), [](const Settings &s) { return QVariant(s.customWordsThreshold()); }, [](Settings &s, const QVariant &v) { s.setCustomWordsThreshold(v.toDouble()); }},
    {QStringLiteral("Text/fillerRemoval"), [](const Settings &s) { return QVariant(s.fillerRemoval()); }, [](Settings &s, const QVariant &v) { s.setFillerRemoval(v.toBool()); }},
    {QStringLiteral("Text/trailingSpace"), [](const Settings &s) { return QVariant(s.trailingSpace()); }, [](Settings &s, const QVariant &v) { s.setTrailingSpace(v.toBool()); }},
    {QStringLiteral("Text/hookEnabled"), [](const Settings &s) { return QVariant(s.hookEnabled()); }, [](Settings &s, const QVariant &v) { s.setHookEnabled(v.toBool()); }},
    {QStringLiteral("Text/hookPath"), [](const Settings &s) { return QVariant(s.hookPath()); }, [](Settings &s, const QVariant &v) { s.setHookPath(v.toString()); }},
    {QStringLiteral("PostProcess/enabled"), [](const Settings &s) { return QVariant(s.postProcessEnabled()); }, [](Settings &s, const QVariant &v) { s.setPostProcessEnabled(v.toBool()); }},
    {QStringLiteral("PostProcess/always"), [](const Settings &s) { return QVariant(s.postProcessAlways()); }, [](Settings &s, const QVariant &v) { s.setPostProcessAlways(v.toBool()); }},
    {QStringLiteral("PostProcess/provider"), [](const Settings &s) { return QVariant(s.postProcessProvider()); }, [](Settings &s, const QVariant &v) { s.setPostProcessProvider(v.toString()); }},
    {QStringLiteral("PostProcess/prompt"), [](const Settings &s) { return QVariant(s.postProcessPrompt()); }, [](Settings &s, const QVariant &v) { s.setPostProcessPrompt(v.toString()); }},
    {QStringLiteral("PostProcess/timeoutSeconds"), [](const Settings &s) { return QVariant(s.postProcessTimeoutSeconds()); }, [](Settings &s, const QVariant &v) { s.setPostProcessTimeoutSeconds(v.toInt()); }},
    {QStringLiteral("PostProcess/minLengthRatio"), [](const Settings &s) { return QVariant(s.postProcessMinLengthRatio()); }, [](Settings &s, const QVariant &v) { s.setPostProcessMinLengthRatio(v.toDouble()); }},
    {QStringLiteral("PostProcess/maxLengthRatio"), [](const Settings &s) { return QVariant(s.postProcessMaxLengthRatio()); }, [](Settings &s, const QVariant &v) { s.setPostProcessMaxLengthRatio(v.toDouble()); }},
    {QStringLiteral("Feedback/soundsEnabled"), [](const Settings &s) { return QVariant(s.soundsEnabled()); }, [](Settings &s, const QVariant &v) { s.setSoundsEnabled(v.toBool()); }},
    {QStringLiteral("Feedback/volume"), [](const Settings &s) { return QVariant(s.soundVolume()); }, [](Settings &s, const QVariant &v) { s.setSoundVolume(v.toDouble()); }},
    {QStringLiteral("Feedback/outputDevice"), [](const Settings &s) { return QVariant(s.soundOutputDevice()); }, [](Settings &s, const QVariant &v) { s.setSoundOutputDevice(v.toString()); }},
    {QStringLiteral("Capsule/style"), [](const Settings &s) { return QVariant(s.capsuleStyle()); }, [](Settings &s, const QVariant &v) { s.setCapsuleStyle(v.toString()); }},
    {QStringLiteral("Capsule/color"), [](const Settings &s) { return QVariant(s.capsuleColor()); }, [](Settings &s, const QVariant &v) { s.setCapsuleColor(v.toString()); }},
    {QStringLiteral("Capsule/size"), [](const Settings &s) { return QVariant(s.capsuleSize()); }, [](Settings &s, const QVariant &v) { s.setCapsuleSize(v.toString()); }},
    {QStringLiteral("Capsule/position"), [](const Settings &s) { return QVariant(s.capsulePosition()); }, [](Settings &s, const QVariant &v) { s.setCapsulePosition(v.toString()); }},
    {QStringLiteral("Capsule/theme"), [](const Settings &s) { return QVariant(s.capsuleTheme()); }, [](Settings &s, const QVariant &v) { s.setCapsuleTheme(v.toString()); }},
    {QStringLiteral("Delivery/pasteDelayMs"), [](const Settings &s) { return QVariant(s.pasteDelayMs()); }, [](Settings &s, const QVariant &v) { s.setPasteDelayMs(v.toInt()); }},
    // 0.9: the automatic update check (Application → Updates).
    {QStringLiteral("Updates/checkAutomatically"), [](const Settings &s) { return QVariant(s.updateCheckAutomatically()); }, [](Settings &s, const QVariant &v) { s.setUpdateCheckAutomatically(v.toBool()); }}
    };
    return fields;
}
// ---- Window frame without the system title bar ---------------------------

/// Corner radius, the same as `windowRadius` in Settings.qml.
constexpr int kWindowRadius = 12;

/// Region rounded at the requested corners, in logical pixels: the shape the
/// compositor blurs behind the sidebar must not go past the corners.
QRegion roundedRegion(const QRect &rect, int radius, bool left, bool right)
{
    QPainterPath rounded;
    rounded.addRoundedRect(QRectF(rect), radius, radius);
    // Union of regions, not of paths: two overlapping paths would become a
    // hole in the polygon's even-odd fill.
    QRegion region(rounded.toFillPolygon().toPolygon());
    if (!left) {
        region += QRegion(rect.left(), rect.top(), radius, rect.height());
    }
    if (!right) {
        region += QRegion(rect.right() + 1 - radius, rect.top(), radius, rect.height());
    }
    return region;
}

/// The shadow the way KWin expects it: the eight WindowShadow tiles, in the
/// theme's color. Before 0.7 it was a single black layer with its own numbers.
void attachShadowTiles(KWindowShadow *shadow, qreal dpr, bool dark)
{
    const WindowShadowTiles tiles = windowShadowTiles(kWindowRadius, dpr, dark);
    auto tile = [](const QImage &image) {
        auto t = KWindowShadowTile::Ptr::create();
        t->setImage(image);
        return t;
    };
    shadow->setTopLeftTile(tile(tiles.topLeft));
    shadow->setTopTile(tile(tiles.top));
    shadow->setTopRightTile(tile(tiles.topRight));
    shadow->setRightTile(tile(tiles.right));
    shadow->setBottomRightTile(tile(tiles.bottomRight));
    shadow->setBottomTile(tile(tiles.bottom));
    shadow->setBottomLeftTile(tile(tiles.bottomLeft));
    shadow->setLeftTile(tile(tiles.left));
    shadow->setPadding(windowShadowPadding());
}

const GenericField *findField(const QString &key)
{
    for (const GenericField &f : genericFields()) {
        if (f.key == key) {
            return &f;
        }
    }
    return nullptr;
}
} // namespace

struct SettingsBackend::Private {
    Settings settings;
    SecretStore secrets;
    QNetworkAccessManager nam;
    QString status;
    QStringList deviceNames;
    QStringList deviceIds;
    QStringList outputNames;
    QStringList outputIds;
    QString shortcutText;
    /// 0.9: the last update state the daemon reported.
    QVariantMap updateStatus;
    /// The capsule preview on screen (`surr --preview`), if it is running.
    QPointer<QProcess> preview;

    /**
     * The screen's draft. QML writes here; only Apply carries it over to
     * `Settings`.
     *
     * `stored` is the copy of what is saved on disk. The "dirty" state that
     * lights up the Apply button is the comparison between the two — never a
     * "was touched" flag: bumping a control and undoing it has to turn the
     * button off again, otherwise it stops working as an alarm.
     *
     * The API keys are deliberately not part of it. They have their own
     * button (Save/Delete), go to KWallet right away and are not undone by
     * Cancel.
     */
    struct Draft {
        QString provider;
        QString groqModel;
        QString language;
        QString cepifyBaseUrl;
        QString hotwords;
        QString replacements;
        QString inputDeviceId;
        bool autoPaste = true;
        bool terminalPaste = false;
        bool autostart = false;
        bool debugKeepAudio = false;
        QString interfaceLanguage;
        int minimumHoldMs = 450;
        bool operator==(const Draft &) const = default;
    };
    Draft draft;
    Draft stored;

    /// The 0.2 generic draft ("Group/key" → value) and the saved copy.
    QVariantMap genericDraft;
    QVariantMap genericStored;
    int revision = 0;

    QVariant readGeneric(const QString &key)
    {
        if (const GenericField *f = findField(key)) {
            return f->get(settings);
        }
        // Per-provider groups: PostProcess.<id>/baseUrl and /model.
        const QString group = key.section(QLatin1Char('/'), 0, 0);
        const QString name = key.section(QLatin1Char('/'), 1);
        if (group.startsWith(QLatin1String("PostProcess.")) && name == QLatin1String("baseUrl")) {
            return settings.postProcessBaseUrl(group.mid(12));
        }
        if (group.startsWith(QLatin1String("PostProcess.")) && name == QLatin1String("model")) {
            return settings.postProcessModel(group.mid(12));
        }
        // 0.8, per cloud provider: Transcription.<id>/model and /baseUrl.
        // Groq and the own server fall back to the usual keys (groqModel,
        // cepifyBaseUrl) inside Settings itself.
        if (group.startsWith(QLatin1String("Transcription.")) && name == QLatin1String("model")) {
            return settings.transcriptionModel(group.mid(14));
        }
        if (group.startsWith(QLatin1String("Transcription.")) && name == QLatin1String("baseUrl")) {
            return settings.transcriptionBaseUrl(group.mid(14));
        }
        return {};
    }
    void writeGeneric(const QString &key, const QVariant &value)
    {
        if (const GenericField *f = findField(key)) {
            f->set(settings, value);
            return;
        }
        const QString group = key.section(QLatin1Char('/'), 0, 0);
        const QString name = key.section(QLatin1Char('/'), 1);
        if (group.startsWith(QLatin1String("PostProcess.")) && name == QLatin1String("baseUrl")) {
            settings.setPostProcessBaseUrl(group.mid(12), value.toString());
        } else if (group.startsWith(QLatin1String("PostProcess.")) && name == QLatin1String("model")) {
            settings.setPostProcessModel(group.mid(12), value.toString());
        } else if (group.startsWith(QLatin1String("Transcription.")) && name == QLatin1String("model")) {
            settings.setTranscriptionModel(group.mid(14), value.toString());
        } else if (group.startsWith(QLatin1String("Transcription.")) && name == QLatin1String("baseUrl")) {
            settings.setTranscriptionBaseUrl(group.mid(14), value.toString());
        }
    }

    Draft fromSettings()
    {
        Draft v;
        v.provider = settings.provider();
        v.groqModel = settings.groqModel();
        v.language = settings.language();
        v.cepifyBaseUrl = settings.cepifyBaseUrl();
        v.hotwords = settings.hotwords();
        v.replacements = settings.replacements();
        v.inputDeviceId = settings.inputDeviceId();
        v.autoPaste = settings.autoPaste();
        v.terminalPaste = settings.terminalPasteMode();
        v.autostart = settings.autostart();
        v.debugKeepAudio = settings.debugKeepAudio();
        v.interfaceLanguage = settings.interfaceLanguage();
        v.minimumHoldMs = settings.minimumHoldMs();
        return v;
    }
};

SettingsBackend::SettingsBackend(QObject *parent) : QObject(parent), d(new Private)
{
    ProxyResolver::applyToApplication();

    for (const auto &[id, name] : AudioRecorder::availableInputs()) {
        d->deviceIds.append(id);
        d->deviceNames.append(name);
    }
    for (const QAudioDevice &o : QMediaDevices::audioOutputs()) {
        d->outputIds.append(QString::fromUtf8(o.id()));
        d->outputNames.append(o.description());
    }

    connect(&d->secrets, &SecretStore::readyChanged, this, [this](bool) {
        Q_EMIT secretsChanged();
        if (d->secrets.isUsingFallback()) {
            setStatus(i18n("KWallet is not available; the keys are kept in a "
                           "local file with restricted permissions."));
        }
    });
    d->secrets.open();

    d->stored = d->fromSettings();
    d->draft = d->stored;

    // 0.9: the update state comes from the daemon, which is the one that
    // checks. When it disappears and comes back (the version swap), the
    // window asks again.
    QDBusConnection::sessionBus().connect(QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
                                          QStringLiteral("br.com.cepify.Surr.Control"),
                                          QStringLiteral("updateStatusChanged"), this, SLOT(setUpdateStatus(QString)));
    auto *daemonWatcher = new QDBusServiceWatcher(QStringLiteral(SURR_APP_ID), QDBusConnection::sessionBus(),
                                                  QDBusServiceWatcher::WatchForRegistration, this);
    connect(daemonWatcher, &QDBusServiceWatcher::serviceRegistered, this, &SettingsBackend::refreshUpdateStatus);
    refreshUpdateStatus();
}

SettingsBackend::~SettingsBackend()
{
    // Closing the window does not cut the preview: it disappears by itself in
    // a few seconds. The QProcess leaves the object tree so it does not die
    // along with it (its destructor would kill the child and wait, blocking
    // the exit).
    if (d->preview && d->preview->state() != QProcess::NotRunning) {
        d->preview->setParent(nullptr);
    }
    delete d;
}

// They write to the draft, never to Settings: apply() is the one that saves.
// Two variants because QString comes in by const reference and the scalars
// by value — the signature has to match the one in the header.
#define SURR_STR_PROP(getter, setter, field)                                  \
    QString SettingsBackend::getter() const { return d->draft.field; }        \
    void SettingsBackend::setter(const QString &value)                        \
    {                                                                         \
        if (d->draft.field == value) return;                                  \
        d->draft.field = value;                                               \
        Q_EMIT changed();                                                     \
        Q_EMIT dirtyChanged();                                                \
    }

#define SURR_VAL_PROP(type, getter, setter, field)                            \
    type SettingsBackend::getter() const { return d->draft.field; }           \
    void SettingsBackend::setter(type value)                                  \
    {                                                                         \
        if (d->draft.field == value) return;                                  \
        d->draft.field = value;                                               \
        Q_EMIT changed();                                                     \
        Q_EMIT dirtyChanged();                                                \
    }

SURR_STR_PROP(provider, setProvider, provider)
SURR_STR_PROP(groqModel, setGroqModel, groqModel)
SURR_STR_PROP(language, setLanguage, language)
SURR_STR_PROP(cepifyBaseUrl, setCepifyBaseUrl, cepifyBaseUrl)
SURR_STR_PROP(hotwords, setHotwords, hotwords)
SURR_STR_PROP(replacements, setReplacements, replacements)
SURR_STR_PROP(inputDeviceId, setInputDeviceId, inputDeviceId)
SURR_STR_PROP(interfaceLanguage, setInterfaceLanguage, interfaceLanguage)
SURR_VAL_PROP(bool, autoPaste, setAutoPaste, autoPaste)
SURR_VAL_PROP(bool, terminalPaste, setTerminalPaste, terminalPaste)
SURR_VAL_PROP(bool, autostart, setAutostart, autostart)
SURR_VAL_PROP(bool, debugKeepAudio, setDebugKeepAudio, debugKeepAudio)
SURR_VAL_PROP(int, minimumHoldMs, setMinimumHoldMs, minimumHoldMs)
#undef SURR_STR_PROP
#undef SURR_VAL_PROP

bool SettingsBackend::isDirty() const
{
    return !(d->draft == d->stored) || d->genericDraft != d->genericStored;
}

int SettingsBackend::revision() const { return d->revision; }
QString SettingsBackend::version() const { return QStringLiteral(SURR_VERSION_STRING); }
QString SettingsBackend::shortcutText() const { return d->shortcutText; }

void SettingsBackend::setShortcutText(const QString &text)
{
    if (text == d->shortcutText) {
        return;
    }
    d->shortcutText = text;
    Q_EMIT shortcutTextChanged();
}

QVariant SettingsBackend::v(const QString &key, int) const
{
    if (!d->genericDraft.contains(key)) {
        // First read: reads from what is saved and keeps it in both copies, so
        // "dirty" remains a comparison.
        const QVariant stored = d->readGeneric(key);
        d->genericStored.insert(key, stored);
        d->genericDraft.insert(key, stored);
    }
    return d->genericDraft.value(key);
}

void SettingsBackend::setV(const QString &key, const QVariant &value)
{
    v(key); // makes sure the saved copy exists
    QVariant typed = value;
    const QVariant stored = d->genericStored.value(key);
    if (stored.isValid() && typed.canConvert(stored.metaType())) {
        typed.convert(stored.metaType()); // QML sends a double where the surrrc has an int
    }
    if (d->genericDraft.value(key) == typed) {
        return;
    }
    d->genericDraft.insert(key, typed);
    ++d->revision;
    Q_EMIT changed();
    Q_EMIT dirtyChanged();
}

Settings *SettingsBackend::settingsStore() const { return &d->settings; }
SecretStore *SettingsBackend::secretStore() const { return &d->secrets; }
void SettingsBackend::notifyChanged(const QString &message) { secretChanged(message); }
void SettingsBackend::showStatus(const QString &message) { setStatus(message); }

QString SettingsBackend::testPhrase(const QString &text) const
{
    TextContext c;
    c.vocabulary = d->draft.hotwords;
    c.customWords = v(QStringLiteral("Text/customWords")).toString();
    c.customWordsThreshold = v(QStringLiteral("Text/customWordsThreshold")).toDouble();
    c.removeFillers = v(QStringLiteral("Text/fillerRemoval")).toBool();
    c.replacements = d->draft.replacements;
    c.speechMs = 5000; // test phrase: real speech, no phantom guard
    const TextOutcome o = TextPipeline::process(text, c);
    if (!o.noSpeech) {
        return o.text;
    }
    // TextPipeline reports the reason as a fixed English code (it also goes to
    // the log); the window shows it in the interface language.
    const QString reason = o.reason == QLatin1String("vocabulary echo") ? i18n("vocabulary echo")
        : o.reason == QLatin1String("phantom phrase")                   ? i18n("phantom phrase")
                                                                        : o.reason;
    return i18n("(discarded as \"no speech\": %1)", reason);
}

bool SettingsBackend::hasGroqKey() const
{
    return groqKeyFromEnvironment() || d->secrets.has(QLatin1String(SecretStore::kGroqKey));
}
bool SettingsBackend::hasCepifyKey() const
{
    return d->secrets.has(QLatin1String(SecretStore::kCepifyKey));
}
bool SettingsBackend::groqKeyFromEnvironment() { return SecretStore::groqKeyComesFromEnvironment(); }
bool SettingsBackend::walletAvailable() const { return !d->secrets.isUsingFallback(); }
QStringList SettingsBackend::inputDevices() const { return d->deviceNames; }
QStringList SettingsBackend::inputDeviceIds() const { return d->deviceIds; }
QStringList SettingsBackend::outputDevices() const { return d->outputNames; }
QStringList SettingsBackend::outputDeviceIds() const { return d->outputIds; }
QString SettingsBackend::statusMessage() const { return d->status; }

void SettingsBackend::setStatus(const QString &message)
{
    d->status = message;
    Q_EMIT statusChanged();
}

void SettingsBackend::secretChanged(const QString &message)
{
    setStatus(message);
    Q_EMIT secretsChanged();
    // The key stays out of the draft, so it does not ride along with Apply —
    // and when nothing else changed, OK does not even talk to the daemon
    // (`isDirty()` is false). Without this notice, saving only the key leaves
    // the daemon with the one it read at startup: "Test connection" says OK,
    // because it tests here with the new key, and dictation complains "key
    // not configured".
    //
    // Here the window stays open, so fire-and-forget is enough: the event
    // loop drains the message by itself. It is OK that has to wait for the
    // watcher, because it exits right after.
    notifyDaemon();
}

void SettingsBackend::setGroqKey(const QString &key)
{
    secretChanged(d->secrets.write(QLatin1String(SecretStore::kGroqKey), key.trimmed())
                      ? i18n("Groq key saved to KWallet.")
                      : i18n("Could not save the key."));
}

void SettingsBackend::clearGroqKey()
{
    d->secrets.remove(QLatin1String(SecretStore::kGroqKey));
    secretChanged(i18n("Groq key removed."));
}

void SettingsBackend::setCepifyKey(const QString &key)
{
    secretChanged(d->secrets.write(QLatin1String(SecretStore::kCepifyKey), key.trimmed())
                      ? i18n("Own service key saved to KWallet.")
                      : i18n("Could not save the key."));
}

void SettingsBackend::clearCepifyKey()
{
    d->secrets.remove(QLatin1String(SecretStore::kCepifyKey));
    secretChanged(i18n("Own service key removed."));
}

bool SettingsBackend::legacyKeyAvailable() const
{
    return !SecretStore::findLegacyGroqKey().isEmpty();
}

bool SettingsBackend::importLegacyKey()
{
    const QString legacy = SecretStore::findLegacyGroqKey();
    if (legacy.isEmpty()) {
        setStatus(i18n("No key found in the old configuration."));
        return false;
    }
    const bool ok = d->secrets.write(QLatin1String(SecretStore::kGroqKey), legacy);
    secretChanged(ok ? i18n("Key imported from Sussurro to KWallet. "
                            "The original file was not changed.")
                     : i18n("Could not save the imported key."));
    return ok;
}

void SettingsBackend::authorizePaste()
{
    // The daemon is the one that keeps the portal session; asking from here
    // would open a session that would die along with this window.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("authorizePaste"));
    const auto reply = QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
    Q_UNUSED(reply)
    setStatus(i18n("Request sent — confirm in the system dialog."));
}

void SettingsBackend::previewCapsule(const QString &style, const QString &color, const QString &size,
                                     const QString &position, const QString &theme)
{
    // One preview at a time: clicking again (with another style) replaces the
    // one on screen. Ending it ourselves is not an error: drop the warning
    // hook before the kill.
    if (d->preview && d->preview->state() != QProcess::NotRunning) {
        disconnect(d->preview, &QProcess::errorOccurred, nullptr, nullptr);
        d->preview->kill();
    }
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, process, [process](int exitCode, QProcess::ExitStatus status) {
        // Exiting with an error is not a QProcess errorOccurred: without
        // this, a preview that does not open would go unnoticed.
        if (status == QProcess::NormalExit && exitCode != 0) {
            qCWarning(SURR_UI) << "the capsule preview exited with code" << exitCode;
        }
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        qCWarning(SURR_UI) << "the capsule preview did not open:" << error;
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
        }
    });
    // The child's output goes straight to the parent's: without pipes, the
    // preview does not die of SIGPIPE when writing to the log after the
    // window has closed.
    process->setProcessChannelMode(QProcess::ForwardedChannels);
    process->setProgram(QCoreApplication::applicationFilePath());
    process->setArguments({QStringLiteral("--preview"),
                           QStringLiteral("--capsule-style"), style,
                           QStringLiteral("--capsule-color"), color,
                           QStringLiteral("--capsule-size"), size,
                           QStringLiteral("--capsule-position"), position,
                           QStringLiteral("--capsule-theme"), theme});
    process->start();
    d->preview = process;
    setStatus(i18n("The capsule shows on screen for a few seconds, without recording anything."));
}

void SettingsBackend::configureShortcut()
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("configureShortcut"));
    QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
    setStatus(i18n("Opening the system shortcuts…"));
}

void SettingsBackend::refreshShortcut()
{
    // "Pause" is only the initial suggestion: the user may have changed the
    // key in the Plasma settings, and only the daemon (owner of the portal
    // session) knows the current one. Asynchronous, like the rest of the
    // window: without a daemon, the reply is an error and the drawn key simply
    // does not appear — never a guess.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("triggerDescription"));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusPendingReply<QString> reply = *w;
        setShortcutText(reply.isError() ? QString() : reply.value().trimmed());
    });
}

QVariantMap SettingsBackend::updateStatus() const { return d->updateStatus; }

void SettingsBackend::setUpdateStatus(const QString &json)
{
    d->updateStatus = QJsonDocument::fromJson(json.toUtf8()).object().toVariantMap();
    Q_EMIT updateStatusChanged();
}

void SettingsBackend::refreshUpdateStatus()
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"), QStringLiteral("br.com.cepify.Surr.Control"),
        QStringLiteral("updateStatus"));
    message.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusPendingReply<QString> reply = *w;
        if (!reply.isError()) {
            setUpdateStatus(reply.value());
        }
    });
}

void SettingsBackend::callDaemon(const QString &method)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"), QStringLiteral("br.com.cepify.Surr.Control"), method);
    message.setAutoStartService(false);
    QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
}

void SettingsBackend::checkForUpdates() { callDaemon(QStringLiteral("checkForUpdates")); }
void SettingsBackend::installUpdate() { callDaemon(QStringLiteral("installUpdate")); }
void SettingsBackend::skipUpdate() { callDaemon(QStringLiteral("skipUpdate")); }

void SettingsBackend::apply()
{
    if (!isDirty()) {
        return;
    }
    applyDraft();
    // The window stays open: the event loop keeps spinning and drains the
    // message by itself, so there is no need to wait for the reply here.
    notifyDaemon();
}

void SettingsBackend::applyAndClose()
{
    if (!isDirty()) {
        QCoreApplication::quit();
        return;
    }
    applyDraft();

    // Here the process ends right after, and that changes everything: an
    // asynchronous D-Bus message has not yet gone to the socket at that
    // moment. Measured — with `apply()` followed by an immediate exit, the
    // file was written and the daemon received nothing. Waiting for the
    // watcher is what guarantees delivery, and it is not a nested event loop:
    // it is the normal loop continuing to spin until the signal arrives.
    auto *watcher = new QDBusPendingCallWatcher(notifyDaemon(), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [](QDBusPendingCallWatcher *w) {
                w->deleteLater();
                QCoreApplication::quit();
            });
    // Safety net: without a running daemon the error comes back fast, but if
    // nothing comes back the window cannot stay stuck open.
    QTimer::singleShot(2000, qApp, &QCoreApplication::quit);
}

void SettingsBackend::applyDraft()
{
    // Pushes only what changed. `setAutostart` writes (or deletes) the
    // autostart .desktop: rewriting that file because of another option on the
    // same screen would be a gratuitous side effect.
#define SURR_PUSH(field, settingsSetter)                                      \
    if (!(d->draft.field == d->stored.field)) d->settings.settingsSetter(d->draft.field)
    SURR_PUSH(provider, setProvider);
    SURR_PUSH(groqModel, setGroqModel);
    SURR_PUSH(language, setLanguage);
    SURR_PUSH(cepifyBaseUrl, setCepifyBaseUrl);
    SURR_PUSH(hotwords, setHotwords);
    SURR_PUSH(replacements, setReplacements);
    SURR_PUSH(inputDeviceId, setInputDeviceId);
    SURR_PUSH(autoPaste, setAutoPaste);
    SURR_PUSH(terminalPaste, setTerminalPasteMode);
    SURR_PUSH(autostart, setAutostart);
    SURR_PUSH(debugKeepAudio, setDebugKeepAudio);
    SURR_PUSH(interfaceLanguage, setInterfaceLanguage);
    SURR_PUSH(minimumHoldMs, setMinimumHoldMs);
#undef SURR_PUSH
    for (auto it = d->genericDraft.cbegin(); it != d->genericDraft.cend(); ++it) {
        if (d->genericStored.value(it.key()) != it.value()) {
            d->writeGeneric(it.key(), it.value());
        }
    }
    d->genericStored = d->genericDraft;

    // KConfig's writeEntry only touches the in-memory copy. Without this sync
    // nothing reaches the disk — and this process ends without destroying the
    // SettingsWindow, so there is no second chance in the destructor.
    d->settings.save();

    d->stored = d->draft;
    // The window switches language at once; the daemon follows on
    // reloadSettings (ApplicationController::applyLiveSettings).
    InterfaceLanguage::apply(d->stored.interfaceLanguage);
    Q_EMIT dirtyChanged();
    setStatus(i18n("Settings applied."));
}

QDBusPendingCall SettingsBackend::notifyDaemon()
{
    // Asynchronous, no nested event loop. If the daemon is not running, the
    // call comes back with an error and it does not matter: it reads the file
    // at the next startup.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("reloadSettings"));
    return QDBusConnection::sessionBus().asyncCall(message);
}

void SettingsBackend::testProvider()
{
    // A minimal, silent WAV is enough to prove credentials and network
    // without recording the user's voice or spending real audio.
    setStatus(i18n("Testing…"));

    auto *temp = new QTemporaryFile(this);
    temp->setFileTemplate(QDir::tempPath() + QStringLiteral("/surr-test-XXXXXX.wav"));
    if (!temp->open()) {
        setStatus(i18n("Could not create the test file."));
        return;
    }
    const QByteArray silence(16000 * 2, '\0'); // 1 s
    temp->write(WavWriter::buildHeader({16000, 1, 16}, silence.size()));
    temp->write(silence);
    temp->flush();

    // The draft, not what is saved: the button tests what is on screen,
    // otherwise changing the address and testing would measure the old one.
    QString id = d->draft.provider;
    if (id == QLatin1String("local")) {
        id = v(QStringLiteral("Transcription/cloudProvider")).toString();
    }
    if (!TranscriptionProfiles::find(id)) {
        id = QStringLiteral("groq");
    }
    auto *provider = new CloudProvider(TranscriptionProfiles::get(id), &d->nam, this);
    provider->setBaseUrl(v(QStringLiteral("Transcription.%1/baseUrl").arg(id)).toString());
    provider->setModel(v(QStringLiteral("Transcription.%1/model").arg(id)).toString());
    provider->setApiKey(Services::transcriptionKey(id, d->settings, d->secrets).key);

    connect(provider, &ITranscriptionProvider::finished, this,
            [this, provider, temp](const TranscriptionResult &r) {
                setStatus(i18n("Connection OK — %1 responded in %2 ms.", provider->displayName(),
                               static_cast<qlonglong>(r.latency.count())));
                provider->deleteLater();
                temp->deleteLater();
            });
    connect(provider, &ITranscriptionProvider::failed, this,
            [this, provider, temp](const TranscriptionFailure &f) {
                // Silence may come back as "nothing recognized": that still
                // proves that credentials and network are right.
                setStatus(f.kind == TranscriptionError::EmptyResult
                              ? i18n("Connection OK (the test audio is silent).")
                              : f.message);
                provider->deleteLater();
                temp->deleteLater();
            });

    ITranscriptionProvider::Options options;
    options.language = d->draft.language;
    provider->transcribe(temp->fileName(), options);
}


// --------------------------------------------------------------------------

SettingsWindow::SettingsWindow(QObject *parent, const QString &initialPage) : QObject(parent)
{
    m_backend = new SettingsBackend(this);
    m_view = new QQuickView;
    m_view->setTitle(i18n("Surr — Settings"));
    m_view->setResizeMode(QQuickView::SizeRootObjectToView);
    // Side navigation + form: 980×700 opens comfortably on an ordinary
    // monitor, and 760×520 is the minimum at which nothing gets cut (checked
    // in the F2.3 snapshots).
    m_view->resize(980, 700);
    m_view->setMinimumSize(QSize(760, 520));
    // No system frame: the Breeze title bar clashed with the look. QML takes
    // its place (drag, double click, buttons, resize edges); the shadow is the
    // KWindowShadow one, below.
    m_view->setFlags(m_view->flags() | Qt::FramelessWindowHint);
    // Transparent background: the sidebar lets the wallpaper blurred by KWin
    // show through (see updateBlur). The format with alpha has to come before
    // the window exists; QML paints every area, so without the effect nothing
    // is actually transparent.
    QSurfaceFormat format = m_view->format();
    format.setAlphaBufferSize(8);
    m_view->setFormat(format);
    m_view->setColor(Qt::transparent);
    // The pages call KI18n.i18n() and the Kirigami Addons components call
    // i18n()/i18ndc(); without KDE's translation context both fail with a
    // ReferenceError (measured with the snapshot tool, on the password field).
    // KLocalizedQmlContext also re-evaluates those bindings when the
    // interface language changes (InterfaceLanguage::apply).
    KLocalization::setupLocalizedContext(m_view->engine());
    m_view->rootContext()->setContextProperty(QStringLiteral("backend"), m_backend);
    m_view->rootContext()->setContextProperty(QStringLiteral("initialPage"), initialPage);
    auto *nam = new QNetworkAccessManager(this);
    m_models = new ModelsBackend(m_backend, this);
    m_history = new HistoryModel(m_backend->settingsStore(), m_backend->secretStore(), nam, this);
    m_file = new FileBackend(m_backend->settingsStore(), m_backend->secretStore(), this);
    m_post = new PostProcessBackend(m_backend, m_backend->settingsStore(), m_backend->secretStore(), nam, this);
    m_stt = new TranscriptionBackend(m_backend, m_backend->settingsStore(), m_backend->secretStore(), nam, this);
    connect(m_history, &HistoryModel::notice, m_backend, &SettingsBackend::showStatus);
    connect(m_post, &PostProcessBackend::notice, m_backend, &SettingsBackend::showStatus);
    m_view->rootContext()->setContextProperty(QStringLiteral("models"), m_models);
    m_view->rootContext()->setContextProperty(QStringLiteral("history"), m_history);
    m_view->rootContext()->setContextProperty(QStringLiteral("fileJob"), m_file);
    m_view->rootContext()->setContextProperty(QStringLiteral("post"), m_post);
    m_view->rootContext()->setContextProperty(QStringLiteral("stt"), m_stt);
    m_view->setSource(QUrl(QStringLiteral("qrc:/qt/qml/surr/qml/Settings.qml")));

    if (m_view->status() != QQuickView::Ready) {
        qCWarning(SURR_UI) << "error loading the settings:" << m_view->errors();
    }

    // QML's Qt.quit() emits QQmlEngine::quit, and that link to
    // QCoreApplication is only automatic in QQmlApplicationEngine. Here the
    // window is a QQuickView, which uses a plain QQmlEngine: without this
    // connection, OK and Cancel would not close anything.
    connect(m_view->engine(), &QQmlEngine::quit, qApp, &QCoreApplication::quit);

    // The blurred region follows the window height, and the effect's
    // availability is re-read on each activation: the user may turn KWin's
    // "Blur" on or off with the window open.
    connect(m_view, &QWindow::heightChanged, this, &SettingsWindow::updateBlur);
    connect(m_view, &QWindow::widthChanged, this, &SettingsWindow::updateBlur);
    connect(m_view, &QWindow::activeChanged, this, &SettingsWindow::updateBlur);
    // Maximized, the window touches the screen edges: square corners, no
    // shadow, and the blur becomes a rectangle.
    connect(m_view, &QWindow::windowStateChanged, this, &SettingsWindow::updateBlur);
    connect(m_view, &QWindow::windowStateChanged, this, &SettingsWindow::updateShadow);
    // The sidebar follows the system font (gridUnit): changing the font with
    // the window open changes the width, and the blurred region goes along.
    if (QQuickItem *root = m_view->rootObject()) {
        QQmlProperty(root, QStringLiteral("sidebarWidth")).connectNotifySignal(this, SLOT(updateBlur()));
        // Switching the Plasma theme with the window open changes the shadow color.
        QQmlProperty(root, QStringLiteral("dark")).connectNotifySignal(this, SLOT(updateShadow()));
    }
    // Moved to a screen with another scale, the shadow is rebuilt at its resolution.
    connect(m_view, &QWindow::screenChanged, this, &SettingsWindow::updateShadow);
}

SettingsWindow::~SettingsWindow() { delete m_view; }

void SettingsWindow::show()
{
    m_view->show();
    m_view->requestActivate();
    updateBlur();
    updateShadow();
}

void SettingsWindow::updateShadow()
{
    const bool plain = m_view->windowStates() & (Qt::WindowMaximized | Qt::WindowFullScreen);
    if (plain || !m_view->isVisible()) {
        if (m_shadow) {
            m_shadow->destroy();
        }
        return;
    }
    // The shadow color follows the theme (the `dark` of Settings.qml, which
    // tracks the system palette live), and the tile resolution follows the
    // screen scale: a scale 1 tile on a scale 2 screen comes out blurry.
    QQuickItem *root = m_view->rootObject();
    const bool dark = root && root->property("dark").toBool();
    const qreal dpr = m_view->devicePixelRatio();
    if (m_shadow && m_shadow->isCreated() && dark == m_shadowDark && qFuzzyCompare(dpr, m_shadowDpr)) {
        return;
    }
    if (!m_shadow) {
        m_shadow = new KWindowShadow(this);
        m_shadow->setWindow(m_view);
    }
    // Once created, the shadow does not accept a new tile: undo, swap and redo.
    m_shadow->destroy();
    attachShadowTiles(m_shadow, dpr, dark);
    m_shadowDark = dark;
    m_shadowDpr = dpr;
    // Without a compositor that draws client shadows, the window just has no
    // shadow; nothing else changes.
    if (!m_shadow->create()) {
        qCDebug(SURR_UI) << "window shadow unavailable on this compositor";
    }
}

void SettingsWindow::updateBlur()
{
    QQuickItem *root = m_view->rootObject();
    if (!root || !m_view->isVisible()) {
        return;
    }
    // KWin only announces the blur protocol with the effect on; without it
    // (or on X11 without a compositor), the sidebar stays opaque, as before.
    const bool available = KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);
    if (root->property("translucentSidebar").toBool() != available) {
        qCDebug(SURR_UI) << "blur behind the sidebar:" << (available ? "on" : "off");
    }
    root->setProperty("translucentSidebar", available);
    const int sidebarWidth = root->property("sidebarWidth").toInt();
    const bool plain = m_view->windowStates() & (Qt::WindowMaximized | Qt::WindowFullScreen);
    // Only the sidebar, with the left corners rounded like the window: blur
    // going past the corner would show up as a frosted square.
    const QRect area(0, 0, sidebarWidth, m_view->height());
    KWindowEffects::enableBlurBehind(m_view, available,
                                     plain ? QRegion(area) : roundedRegion(area, kWindowRadius, true, false));
}

} // namespace surr
