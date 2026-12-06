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
/// As chaves da 0.2 que a janela edita pelo rascunho genérico. Cada uma com o
/// getter e o setter tipados do `Settings`: o QML nunca escreve no KConfig
/// por nome solto, e um nome errado aqui não compila.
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
    // 0.9: a verificação automática de atualização (Aplicativo → Atualizações).
    {QStringLiteral("Updates/checkAutomatically"), [](const Settings &s) { return QVariant(s.updateCheckAutomatically()); }, [](Settings &s, const QVariant &v) { s.setUpdateCheckAutomatically(v.toBool()); }}
    };
    return fields;
}
// ---- Moldura da janela sem a barra de título do sistema ------------------

/// Raio dos cantos, o mesmo do `windowRadius` do Settings.qml.
constexpr int kWindowRadius = 12;

/// Região arredondada nos cantos pedidos, em pixels lógicos: a forma que o
/// compositor desfoca atrás da barra lateral não pode passar dos cantos.
QRegion roundedRegion(const QRect &rect, int radius, bool left, bool right)
{
    QPainterPath rounded;
    rounded.addRoundedRect(QRectF(rect), radius, radius);
    // União de regiões, não de caminhos: dois caminhos sobrepostos virariam um
    // buraco no preenchimento par-ímpar do polígono.
    QRegion region(rounded.toFillPolygon().toPolygon());
    if (!left) {
        region += QRegion(rect.left(), rect.top(), radius, rect.height());
    }
    if (!right) {
        region += QRegion(rect.right() + 1 - radius, rect.top(), radius, rect.height());
    }
    return region;
}

/// A sombra como o KWin a espera: os oito ladrilhos do WindowShadow, na cor
/// do tema. Antes da 0.7 eram uma camada só, preta, com números próprios.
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
    /// 0.9: o último estado da atualização que o daemon informou.
    QVariantMap updateStatus;
    /// A prévia da cápsula na tela (`surr --preview`), se estiver rodando.
    QPointer<QProcess> preview;

    /**
     * Rascunho da tela. O QML escreve aqui; só o Aplicar leva para o
     * `Settings`.
     *
     * `stored` é a cópia do que está gravado no disco. O "sujo" que acende o
     * botão Aplicar é a comparação entre os dois — nunca uma marca de
     * "mexeu": esbarrar num controle e desfazer tem de apagar o botão de
     * novo, senão ele deixa de servir de alarme.
     *
     * As chaves de API não entram aqui de propósito. Elas têm botão próprio
     * (Salvar/Apagar), vão para o KWallet na hora e não são desfeitas pelo
     * Cancelar.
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

    /// Rascunho genérico da 0.2 ("Grupo/chave" → valor) e a cópia gravada.
    QVariantMap genericDraft;
    QVariantMap genericStored;
    int revision = 0;

    QVariant readGeneric(const QString &key)
    {
        if (const GenericField *f = findField(key)) {
            return f->get(settings);
        }
        // Grupos por provedor: PostProcess.<id>/baseUrl e /model.
        const QString group = key.section(QLatin1Char('/'), 0, 0);
        const QString name = key.section(QLatin1Char('/'), 1);
        if (group.startsWith(QLatin1String("PostProcess.")) && name == QLatin1String("baseUrl")) {
            return settings.postProcessBaseUrl(group.mid(12));
        }
        if (group.startsWith(QLatin1String("PostProcess.")) && name == QLatin1String("model")) {
            return settings.postProcessModel(group.mid(12));
        }
        // 0.8, por provedor da nuvem: Transcription.<id>/model e /baseUrl. A
        // Groq e o servidor próprio caem nas chaves de sempre (groqModel,
        // cepifyBaseUrl) dentro do próprio Settings.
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
            setStatus(QStringLiteral("O KWallet não está disponível; as chaves ficam num "
                                     "arquivo local com permissão restrita."));
        }
    });
    d->secrets.open();

    d->stored = d->fromSettings();
    d->draft = d->stored;

    // 0.9: o estado da atualização vem do daemon, que é quem verifica. Quando
    // ele some e volta (a troca de versão), a janela pede de novo.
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
    // Fechar a janela não corta a prévia: ela some sozinha em alguns
    // segundos. O QProcess sai da árvore de objetos para não morrer junto
    // (o destrutor dele mataria o filho e esperaria, bloqueando a saída).
    if (d->preview && d->preview->state() != QProcess::NotRunning) {
        d->preview->setParent(nullptr);
    }
    delete d;
}

// Escrevem no rascunho, nunca no Settings: quem grava é o apply().
// Duas variantes porque QString entra por referência const e os escalares
// por valor — a assinatura precisa casar com a do cabeçalho.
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
        // Primeira leitura: lê do gravado e guarda nas duas cópias, para o
        // "sujo" continuar sendo uma comparação.
        const QVariant stored = d->readGeneric(key);
        d->genericStored.insert(key, stored);
        d->genericDraft.insert(key, stored);
    }
    return d->genericDraft.value(key);
}

void SettingsBackend::setV(const QString &key, const QVariant &value)
{
    v(key); // garante a cópia gravada
    QVariant typed = value;
    const QVariant stored = d->genericStored.value(key);
    if (stored.isValid() && typed.canConvert(stored.metaType())) {
        typed.convert(stored.metaType()); // QML manda double onde o surrrc tem int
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
    c.speechMs = 5000; // frase de teste: fala de verdade, sem guarda de fantasma
    const TextOutcome o = TextPipeline::process(text, c);
    return o.noSpeech ? QStringLiteral("(descartado como \"sem fala\": %1)").arg(o.reason) : o.text;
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
    // A chave fica fora do rascunho, então não pega carona no Aplicar — e
    // quando nada mais mudou o OK nem chega a falar com o daemon
    // (`isDirty()` é falso). Sem este aviso, salvar só a chave deixa o
    // daemon com a que ele leu na partida: o "Testar conexão" diz OK, porque
    // testa aqui com a chave nova, e o ditado acusa "chave não configurada".
    //
    // Aqui a janela continua aberta, então disparar e esquecer basta: o
    // event loop escoa a mensagem sozinho. É o OK que precisa esperar o
    // watcher, porque sai em seguida.
    notifyDaemon();
}

void SettingsBackend::setGroqKey(const QString &key)
{
    secretChanged(d->secrets.write(QLatin1String(SecretStore::kGroqKey), key.trimmed())
                      ? QStringLiteral("Chave da Groq salva no KWallet.")
                      : QStringLiteral("Não foi possível salvar a chave."));
}

void SettingsBackend::clearGroqKey()
{
    d->secrets.remove(QLatin1String(SecretStore::kGroqKey));
    secretChanged(QStringLiteral("Chave da Groq removida."));
}

void SettingsBackend::setCepifyKey(const QString &key)
{
    secretChanged(d->secrets.write(QLatin1String(SecretStore::kCepifyKey), key.trimmed())
                      ? QStringLiteral("Chave do serviço próprio salva no KWallet.")
                      : QStringLiteral("Não foi possível salvar a chave."));
}

void SettingsBackend::clearCepifyKey()
{
    d->secrets.remove(QLatin1String(SecretStore::kCepifyKey));
    secretChanged(QStringLiteral("Chave do serviço próprio removida."));
}

bool SettingsBackend::legacyKeyAvailable() const
{
    return !SecretStore::findLegacyGroqKey().isEmpty();
}

bool SettingsBackend::importLegacyKey()
{
    const QString legacy = SecretStore::findLegacyGroqKey();
    if (legacy.isEmpty()) {
        setStatus(QStringLiteral("Nenhuma chave encontrada na configuração antiga."));
        return false;
    }
    const bool ok = d->secrets.write(QLatin1String(SecretStore::kGroqKey), legacy);
    secretChanged(ok ? QStringLiteral("Chave importada do Sussurro para o KWallet. "
                                      "O arquivo original não foi alterado.")
                     : QStringLiteral("Não foi possível gravar a chave importada."));
    return ok;
}

void SettingsBackend::authorizePaste()
{
    // O daemon é quem mantém a sessão do portal; pedir daqui abriria uma
    // sessão que morreria junto com esta janela.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("authorizePaste"));
    const auto reply = QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
    Q_UNUSED(reply)
    setStatus(QStringLiteral("Pedido enviado — confirme no diálogo do sistema."));
}

void SettingsBackend::previewCapsule(const QString &style, const QString &color, const QString &size,
                                     const QString &position, const QString &theme)
{
    // Uma prévia por vez: clicar de novo (com outro estilo) troca a da tela.
    // Encerrada por nós não é erro: sai do aviso antes do kill.
    if (d->preview && d->preview->state() != QProcess::NotRunning) {
        disconnect(d->preview, &QProcess::errorOccurred, nullptr, nullptr);
        d->preview->kill();
    }
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, process, [process](int exitCode, QProcess::ExitStatus status) {
        // Sair com erro não é errorOccurred do QProcess: sem isto, a prévia
        // que não abre passaria em silêncio.
        if (status == QProcess::NormalExit && exitCode != 0) {
            qCWarning(SURR_UI) << "a prévia da cápsula saiu com código" << exitCode;
        }
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        qCWarning(SURR_UI) << "a prévia da cápsula não abriu:" << error;
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
        }
    });
    // Saída do filho direto na do pai: sem canos, a prévia não morre de
    // SIGPIPE ao escrever no log depois que a janela fechou.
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
    setStatus(QStringLiteral("A cápsula aparece na tela por alguns segundos, sem gravar nada."));
}

void SettingsBackend::configureShortcut()
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("configureShortcut"));
    QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
    setStatus(QStringLiteral("Abrindo os atalhos do sistema…"));
}

void SettingsBackend::refreshShortcut()
{
    // O "Pause" é só a sugestão inicial: o usuário pode ter trocado a tecla nas
    // Configurações do Plasma, e só o daemon (dono da sessão do portal) sabe a
    // de agora. Assíncrono, como o resto da janela: sem daemon, a resposta é um
    // erro e a tecla desenhada simplesmente não aparece — nunca um palpite.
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
    // A janela continua aberta: o event loop segue girando e escoa a mensagem
    // sozinho, então aqui não é preciso esperar a resposta.
    notifyDaemon();
}

void SettingsBackend::applyAndClose()
{
    if (!isDirty()) {
        QCoreApplication::quit();
        return;
    }
    applyDraft();

    // Aqui o processo termina logo em seguida, e é isso que muda tudo: uma
    // mensagem D-Bus assíncrona ainda não foi para o socket nesse instante.
    // Medido — com `apply()` seguido de saída imediata, o arquivo era gravado
    // e o daemon não recebia nada. Esperar o watcher é o que garante a
    // entrega, e não é event loop aninhado: é o loop normal continuando a
    // girar até o sinal chegar.
    auto *watcher = new QDBusPendingCallWatcher(notifyDaemon(), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [](QDBusPendingCallWatcher *w) {
                w->deleteLater();
                QCoreApplication::quit();
            });
    // Rede de segurança: sem daemon rodando o erro volta rápido, mas se nada
    // voltar a janela não pode ficar presa aberta.
    QTimer::singleShot(2000, qApp, &QCoreApplication::quit);
}

void SettingsBackend::applyDraft()
{
    // Empurra só o que mudou. `setAutostart` escreve (ou apaga) o .desktop do
    // autostart: reescrever esse arquivo por causa de outra opção da mesma
    // tela seria efeito colateral gratuito.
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

    // O writeEntry do KConfig só mexe na cópia em memória. Sem este sync nada
    // chega ao disco — e este processo termina sem destruir o SettingsWindow,
    // então não existe segunda chance no destrutor.
    d->settings.save();

    d->stored = d->draft;
    // The window switches language at once; the daemon follows on
    // reloadSettings (ApplicationController::applyLiveSettings).
    InterfaceLanguage::apply(d->stored.interfaceLanguage);
    Q_EMIT dirtyChanged();
    setStatus(QStringLiteral("Configurações aplicadas."));
}

QDBusPendingCall SettingsBackend::notifyDaemon()
{
    // Assíncrono, sem event loop aninhado. Se o daemon não estiver rodando,
    // a chamada volta em erro e não faz falta: ele lê o arquivo na próxima
    // partida.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral(SURR_APP_ID), QStringLiteral("/Control"),
        QStringLiteral("br.com.cepify.Surr.Control"), QStringLiteral("reloadSettings"));
    return QDBusConnection::sessionBus().asyncCall(message);
}

void SettingsBackend::testProvider()
{
    // Um WAV mínimo e silencioso serve para provar credencial e rede sem
    // gravar a voz do usuário nem gastar áudio de verdade.
    setStatus(QStringLiteral("Testando…"));

    auto *temp = new QTemporaryFile(this);
    temp->setFileTemplate(QDir::tempPath() + QStringLiteral("/surr-teste-XXXXXX.wav"));
    if (!temp->open()) {
        setStatus(QStringLiteral("Não foi possível criar o arquivo de teste."));
        return;
    }
    const QByteArray silence(16000 * 2, '\0'); // 1 s
    temp->write(WavWriter::buildHeader({16000, 1, 16}, silence.size()));
    temp->write(silence);
    temp->flush();

    // Rascunho, não o gravado: o botão testa o que está na tela, senão
    // trocar o endereço e testar mediria o endereço antigo.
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
                setStatus(QStringLiteral("Conexão OK — %1 respondeu em %2 ms.")
                              .arg(provider->displayName())
                              .arg(r.latency.count()));
                provider->deleteLater();
                temp->deleteLater();
            });
    connect(provider, &ITranscriptionProvider::failed, this,
            [this, provider, temp](const TranscriptionFailure &f) {
                // Silêncio pode voltar como "nada reconhecido": isso ainda
                // prova que credencial e rede estão certas.
                setStatus(f.kind == TranscriptionError::EmptyResult
                              ? QStringLiteral("Conexão OK (o áudio de teste é silencioso).")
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
    m_view->setTitle(QStringLiteral("Surr — Configurações"));
    m_view->setResizeMode(QQuickView::SizeRootObjectToView);
    // Navegação lateral + formulário: 980×700 abre confortável num monitor
    // comum, e 760×520 é o mínimo em que nada corta (conferido nos
    // instantâneos da F2.3).
    m_view->resize(980, 700);
    m_view->setMinimumSize(QSize(760, 520));
    // Sem a moldura do sistema: a barra de título do Breeze destoava do
    // visual. O QML faz as vezes dela (arrastar, clique duplo, botões, bordas
    // de redimensionar); a sombra é a do KWindowShadow, abaixo.
    m_view->setFlags(m_view->flags() | Qt::FramelessWindowHint);
    // Fundo com transparência: a barra lateral deixa ver o papel de parede
    // desfocado pelo KWin (ver updateBlur). O formato com alfa precisa vir
    // antes de a janela existir; o QML pinta todas as áreas, então sem o
    // efeito nada fica transparente de verdade.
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
        qCWarning(SURR_UI) << "erro ao carregar as configurações:" << m_view->errors();
    }

    // O Qt.quit() do QML emite QQmlEngine::quit, e essa ligação com o
    // QCoreApplication só é automática no QQmlApplicationEngine. Aqui a
    // janela é uma QQuickView, que usa um QQmlEngine simples: sem esta
    // conexão, OK e Cancelar não fechariam nada.
    connect(m_view->engine(), &QQmlEngine::quit, qApp, &QCoreApplication::quit);

    // A região desfocada acompanha a altura da janela, e a disponibilidade do
    // efeito é relida a cada ativação: o usuário pode ligar ou desligar o
    // "Desfoque" do KWin com a janela aberta.
    connect(m_view, &QWindow::heightChanged, this, &SettingsWindow::updateBlur);
    connect(m_view, &QWindow::widthChanged, this, &SettingsWindow::updateBlur);
    connect(m_view, &QWindow::activeChanged, this, &SettingsWindow::updateBlur);
    // Maximizada, a janela encosta nas bordas da tela: cantos retos, sem
    // sombra, e o desfoque vira um retângulo.
    connect(m_view, &QWindow::windowStateChanged, this, &SettingsWindow::updateBlur);
    connect(m_view, &QWindow::windowStateChanged, this, &SettingsWindow::updateShadow);
    // A barra lateral acompanha a fonte do sistema (gridUnit): mudar a fonte
    // com a janela aberta muda a largura, e a região desfocada vai junto.
    if (QQuickItem *root = m_view->rootObject()) {
        QQmlProperty(root, QStringLiteral("sidebarWidth")).connectNotifySignal(this, SLOT(updateBlur()));
        // Trocar o tema do Plasma com a janela aberta troca a cor da sombra.
        QQmlProperty(root, QStringLiteral("dark")).connectNotifySignal(this, SLOT(updateShadow()));
    }
    // Levada para uma tela de outra escala, a sombra é refeita na resolução dela.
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
    // A cor da sombra segue o tema (o `dark` do Settings.qml, que acompanha a
    // paleta do sistema ao vivo), e a resolução dos ladrilhos segue a escala
    // da tela: ladrilho de escala 1 numa tela de escala 2 sai borrado.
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
    // Criada, a sombra não aceita ladrilho novo: desfaz, troca e refaz.
    m_shadow->destroy();
    attachShadowTiles(m_shadow, dpr, dark);
    m_shadowDark = dark;
    m_shadowDpr = dpr;
    // Sem compositor que desenhe sombras de cliente, a janela só fica sem
    // sombra; nada além disso muda.
    if (!m_shadow->create()) {
        qCDebug(SURR_UI) << "sombra da janela indisponível neste compositor";
    }
}

void SettingsWindow::updateBlur()
{
    QQuickItem *root = m_view->rootObject();
    if (!root || !m_view->isVisible()) {
        return;
    }
    // O KWin só anuncia o protocolo de desfoque com o efeito ligado; sem ele
    // (ou no X11 sem compositor), a barra lateral fica opaca, como antes.
    const bool available = KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);
    if (root->property("translucentSidebar").toBool() != available) {
        qCDebug(SURR_UI) << "desfoque atrás da barra lateral:" << (available ? "ligado" : "desligado");
    }
    root->setProperty("translucentSidebar", available);
    const int sidebarWidth = root->property("sidebarWidth").toInt();
    const bool plain = m_view->windowStates() & (Qt::WindowMaximized | Qt::WindowFullScreen);
    // Só a barra lateral, com os cantos da esquerda arredondados como a janela:
    // desfoque passando do canto apareceria como um quadrado fosco.
    const QRect area(0, 0, sidebarWidth, m_view->height());
    KWindowEffects::enableBlurBehind(m_view, available,
                                     plain ? QRegion(area) : roundedRegion(area, kWindowRadius, true, false));
}

} // namespace surr
