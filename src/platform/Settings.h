#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>

namespace surr {

/**
 * Configuração não secreta, em KConfig (`~/.config/surrrc`).
 *
 * Chaves de API e o restore token do portal **não** passam por aqui: KConfig
 * grava texto puro. Isso é do `SecretStore`.
 */
class Settings : public QObject
{
    Q_OBJECT
public:
    explicit Settings(QObject *parent = nullptr);
    ~Settings() override;

    // --- Transcrição ---
    /// "local" (a modalidade Local) ou o id de um provedor do catálogo da
    /// nuvem (`TranscriptionProfiles`): "groq", "cepify", "openai"…
    QString provider() const;
    void setProvider(const QString &id);

    /// `Transcription/cloudProvider` (0.8): o provedor da nuvem que volta quando
    /// se troca Local por Nuvem. Com a Nuvem ativa, é o próprio `provider()`.
    QString cloudProvider() const;
    void setCloudProvider(const QString &id);
    /// Modelo da nuvem escolhido para @p provider; sem escolha, o padrão do
    /// catálogo. A Groq continua em `Transcription/groqModel`.
    QString transcriptionModel(const QString &provider) const;
    void setTranscriptionModel(const QString &provider, const QString &model);
    /// Endereço digitado para @p provider (só os personalizados usam). O
    /// servidor próprio continua em `Transcription/cepifyBaseUrl`.
    QString transcriptionBaseUrl(const QString &provider) const;
    void setTranscriptionBaseUrl(const QString &provider, const QString &url);

    QString groqModel() const;             ///< whisper-large-v3-turbo | whisper-large-v3
    void setGroqModel(const QString &model);

    /// ISO-639-1 ("pt"); vazio = detecção automática.
    QString language() const;
    void setLanguage(const QString &code);

    QString cepifyBaseUrl() const;
    void setCepifyBaseUrl(const QString &url);

    QString hotwords() const;
    void setHotwords(const QString &value);

    /// Regras do TextReplacer, uma por linha ("a, b = C"); vazio = nenhuma.
    QString replacements() const;
    void setReplacements(const QString &value);

    // --- Áudio ---
    QString inputDeviceId() const;
    void setInputDeviceId(const QString &id);

    int minimumHoldMs() const;
    void setMinimumHoldMs(int ms);

    int maximumSeconds() const;
    void setMaximumSeconds(int seconds);

    // --- Atalho ---
    QString preferredTrigger() const;
    void setPreferredTrigger(const QString &trigger);

    // --- Entrega ---
    bool autoPaste() const;
    void setAutoPaste(bool enabled);

    /// Ctrl+Shift+V em vez de Ctrl+V (colagem em terminais).
    bool terminalPasteMode() const;
    void setTerminalPasteMode(bool enabled);

    int pasteDelayMs() const;
    void setPasteDelayMs(int ms);

    // --- Aplicativo ---
    bool onboardingDone() const;
    void setOnboardingDone(bool done);

    bool debugKeepAudio() const;
    void setDebugKeepAudio(bool keep);

    /// `App/interfaceLanguage`: system (default), en_US, pt_BR or es. See
    /// InterfaceLanguage.
    QString interfaceLanguage() const;
    void setInterfaceLanguage(const QString &code);

    /// Autostart XDG (`~/.config/autostart/<app-id>.desktop`).
    bool autostart() const;
    void setAutostart(bool enabled);


    // --- 0.2 (Apêndice F.1 do plano) ---
    /// `Local/model`: Identificador do catálogo, ou nome de arquivo .gguf avulso.
    QString localModel() const;
    void setLocalModel(const QString &value);
    /// `Local/accelerator`: auto, gpu ou cpu.
    QString localAccelerator() const;
    void setLocalAccelerator(const QString &value);
    /// `Local/gpuDevice`: UUID da GPU; vazio = escolha automática da GPU dedicada.
    QString localGpuDevice() const;
    void setLocalGpuDevice(const QString &value);
    /// `Local/threads`: 0 = número de núcleos físicos.
    int localThreads() const;
    void setLocalThreads(int value);
    /// `Local/unloadMinutes`: 0 = descarrega logo após transcrever; −1 = nunca.
    int localUnloadMinutes() const;
    void setLocalUnloadMinutes(int value);
    /// `Vad/enabled`: Filtro de silêncio antes de qualquer serviço.
    bool vadEnabled() const;
    void setVadEnabled(bool value);
    /// `Vad/threshold`: Probabilidade mínima de fala.
    double vadThreshold() const;
    void setVadThreshold(double value);
    /// `Vad/paddingMs`: Folga mantida antes e depois da fala.
    int vadPaddingMs() const;
    void setVadPaddingMs(int value);
    /// `Vad/minSpeechMs`: Fala total abaixo disto é "sem fala".
    int vadMinSpeechMs() const;
    void setVadMinSpeechMs(int value);
    /// `Shortcut/mode`: hold, toggle ou hybrid.
    QString shortcutMode() const;
    void setShortcutMode(const QString &value);
    /// `Shortcut/hybridTapMs`: No modo híbrido, toque mais curto que isto trava a gravação.
    int hybridTapMs() const;
    void setHybridTapMs(int value);
    /// `Shortcut/postProcessShortcutEnabled`: Registra o atalho "ditar com pós-processamento".
    bool postProcessShortcutEnabled() const;
    void setPostProcessShortcutEnabled(bool value);
    /// `Shortcut/cancelShortcutEnabled`: Registra o atalho "cancelar".
    bool cancelShortcutEnabled() const;
    void setCancelShortcutEnabled(bool value);
    /// `History/enabled`: Guarda cada ditado.
    bool historyEnabled() const;
    void setHistoryEnabled(bool value);
    /// `History/keepAudio`: Guarda também a gravação.
    bool historyKeepAudio() const;
    void setHistoryKeepAudio(bool value);
    /// `History/paused`: "Pausar histórico" da bandeja.
    bool historyPaused() const;
    void setHistoryPaused(bool value);
    /// `History/textRetentionDays`: 0 = nunca apagar.
    int historyTextRetentionDays() const;
    void setHistoryTextRetentionDays(int value);
    /// `History/audioRetentionDays`: 0 = nunca apagar.
    int historyAudioRetentionDays() const;
    void setHistoryAudioRetentionDays(int value);
    /// `History/audioMaxMb`: 0 = sem teto.
    int historyAudioMaxMb() const;
    void setHistoryAudioMaxMb(int value);
    /// `Text/customWords`: Uma palavra ou expressão por linha.
    QString customWords() const;
    void setCustomWords(const QString &value);
    /// `Text/customWordsThreshold`: Limiar da correção aproximada.
    double customWordsThreshold() const;
    void setCustomWordsThreshold(double value);
    /// `Text/fillerRemoval`: Remove hesitações.
    bool fillerRemoval() const;
    void setFillerRemoval(bool value);
    /// `Text/trailingSpace`: Acrescenta um espaço ao final.
    bool trailingSpace() const;
    void setTrailingSpace(bool value);
    /// `Text/hookEnabled`: Liga o gancho do usuário.
    bool hookEnabled() const;
    void setHookEnabled(bool value);
    /// `Text/hookPath`: Vazio = ~/.config/surr/hooks/transcription.
    QString hookPath() const;
    void setHookPath(const QString &value);
    /// `PostProcess/enabled`: Liga o pós-processamento.
    bool postProcessEnabled() const;
    void setPostProcessEnabled(bool value);
    /// `PostProcess/always`: Pós-processa todo ditado, sem atalho.
    bool postProcessAlways() const;
    void setPostProcessAlways(bool value);
    /// `PostProcess/provider`: Identificador do provedor; vazio = nenhum.
    QString postProcessProvider() const;
    void setPostProcessProvider(const QString &value);
    /// `PostProcess/prompt`: Identificador do prompt em uso.
    QString postProcessPrompt() const;
    void setPostProcessPrompt(const QString &value);
    /// `PostProcess/timeoutSeconds`: Prazo total da chamada.
    int postProcessTimeoutSeconds() const;
    void setPostProcessTimeoutSeconds(int value);
    /// `PostProcess/minLengthRatio`: Resposta menor que isto (relativo à entrada) é rejeitada.
    double postProcessMinLengthRatio() const;
    void setPostProcessMinLengthRatio(double value);
    /// `PostProcess/maxLengthRatio`: Resposta maior que isto (mais 200 caracteres) é rejeitada.
    double postProcessMaxLengthRatio() const;
    void setPostProcessMaxLengthRatio(double value);
    /// `Feedback/soundsEnabled`: Sons de início, fim e erro.
    bool soundsEnabled() const;
    void setSoundsEnabled(bool value);
    /// `Feedback/volume`: De 0 a 1.
    double soundVolume() const;
    void setSoundVolume(double value);
    /// `Feedback/outputDevice`: Saída dos sons; vazio = a padrão do sistema.
    QString soundOutputDevice() const;
    void setSoundOutputDevice(const QString &v);

    // --- Cápsula (0.4) ---
    /// `Capsule/style`: Estilo da cápsula (id do catálogo em
    /// src/qml/capsules/Styles.js). Desconhecido vira a Clássica.
    QString capsuleStyle() const;
    void setCapsuleStyle(const QString &v);
    /// `Capsule/color`: Cor da cápsula. Vazio = a do estilo; "system" = a cor
    /// de destaque do Plasma; "#rrggbb" = a escolhida.
    QString capsuleColor() const;
    void setCapsuleColor(const QString &v);
    /// `Capsule/size`: "small", "medium" ou "large".
    QString capsuleSize() const;
    void setCapsuleSize(const QString &v);
    /// `Capsule/position`: "bottom" ou "top": perto de que borda da tela.
    QString capsulePosition() const;
    void setCapsulePosition(const QString &v);
    /// `Capsule/theme` (0.7): "auto" (segue o tema do Plasma), "light" ou
    /// "dark". Desconhecido vira "auto" no QML.
    QString capsuleTheme() const;
    void setCapsuleTheme(const QString &v);

    // --- Atualização (0.9) ---
    /// `Updates/checkAutomatically`: procura versão nova a cada hora e avisa.
    /// Desligado, nenhuma conexão e nenhum aviso; "Procurar agora" continua.
    bool updateCheckAutomatically() const;
    void setUpdateCheckAutomatically(bool enabled);
    /// `Updates/skippedVersion`: a versão que o usuário pediu para não avisar.
    QString updateSkippedVersion() const;
    void setUpdateSkippedVersion(const QString &version);
    /// `Updates/notifiedVersion` e `Updates/notifiedAt`: o último aviso. A
    /// mesma versão avisa no máximo duas vezes por dia (`UpdatePolicy`).
    QString updateNotifiedVersion() const;
    void setUpdateNotifiedVersion(const QString &version);
    QDateTime updateNotifiedAt() const;
    void setUpdateNotifiedAt(const QDateTime &when);

    /// Grupo `PostProcess.<provedor>`: endereço e modelo escolhidos para cada
    /// provedor. Vazio = o do perfil.
    QString postProcessBaseUrl(const QString &provider) const;
    void setPostProcessBaseUrl(const QString &provider, const QString &url);
    QString postProcessModel(const QString &provider) const;
    void setPostProcessModel(const QString &provider, const QString &model);
    /// Prompts do usuário, em grupos `Prompt.<id>` (`name`, `text`).
    QStringList userPromptIds() const;
    QString userPromptName(const QString &id) const;
    QString userPromptText(const QString &id) const;
    void setUserPrompt(const QString &id, const QString &name, const QString &text);
    void removeUserPrompt(const QString &id);

    void save();

    /// Relê o arquivo do disco, descartando o que estava em memória.
    ///
    /// O KConfig não percebe sozinho que outro processo gravou. O daemon
    /// precisa disto quando a janela de configurações aplica; sem o reparse,
    /// ele seguiria com os valores lidos na partida até o próximo boot.
    void reload();

Q_SIGNALS:
    void changed();

private:
    struct Private;
    Private *d;
};

} // namespace surr
