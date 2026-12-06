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
 * Objeto exposto ao QML das configurações.
 *
 * Roda no processo `--settings`, que **não** liga o layer-shell — por isso
 * aqui a janela é uma janela normal, com decoração e barra de tarefas.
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
    /// Verdadeiro quando o rascunho difere do que está gravado. É o que
    /// acende o botão Aplicar — e o que o faz apagar sozinho quando o valor
    /// volta ao original, que é o ponto de esbarrar sem querer num controle.
    Q_PROPERTY(bool dirty READ isDirty NOTIFY dirtyChanged)
    /// Muda a cada alteração do rascunho genérico: as ligações do QML com
    /// `backend.v(chave, backend.revision)` se reavaliam por ela.
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString version READ version CONSTANT)
    /// O atalho que o portal registrou de fato ("Pause", "Ctrl+Alt+D"),
    /// perguntado ao daemon. Vazio enquanto não há resposta ou sem daemon.
    Q_PROPERTY(QString shortcutText READ shortcutText NOTIFY shortcutTextChanged)
    /// 0.9: o estado da atualização, do daemon (o JSON do `/Control.updateStatus`
    /// em mapa). Vazio sem daemon.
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
     * Rascunho genérico das chaves da 0.2 (Apêndice F.1), por "Grupo/chave".
     * Mesmo modelo das de 0.1.0: o QML escreve aqui, o Aplicar grava.
     * Também aceita "PostProcess.<provedor>/baseUrl" e ".../model".
     */
    Q_INVOKABLE QVariant v(const QString &key, int revision = 0) const;
    Q_INVOKABLE void setV(const QString &key, const QVariant &value);

    Q_INVOKABLE void setGroqKey(const QString &key);
    Q_INVOKABLE void clearGroqKey();
    Q_INVOKABLE void setCepifyKey(const QString &key);
    Q_INVOKABLE void clearCepifyKey();
    /// Importa a chave em texto puro deixada pelo aplicativo anterior.
    Q_INVOKABLE bool importLegacyKey();
    Q_INVOKABLE bool legacyKeyAvailable() const;
    /// Pede ao daemon que abra o diálogo de autorização do portal.
    Q_INVOKABLE void authorizePaste();
    /// Abre a tela do sistema para trocar o atalho.
    Q_INVOKABLE void configureShortcut();
    /// Pergunta ao daemon, sem bloquear, qual é o atalho registrado.
    Q_INVOKABLE void refreshShortcut();
    /// Grava o rascunho, sincroniza o arquivo e avisa o daemon (botão Aplicar).
    Q_INVOKABLE void apply();
    /// Igual ao apply, e fecha a janela quando o daemon confirmar (botão OK).
    Q_INVOKABLE void applyAndClose();
    Q_INVOKABLE void testProvider();
    /// Etapas de texto com o rascunho de agora (página Vocabulário).
    Q_INVOKABLE QString testPhrase(const QString &text) const;
    /// Uma mensagem na barra de status.
    Q_INVOKABLE void showStatus(const QString &message);
    /// 0.9: pedidos ao daemon, que é quem verifica, baixa e entrega ao
    /// supervisor (o download sobrevive à janela fechada).
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void installUpdate();
    Q_INVOKABLE void skipUpdate();
    QVariantMap updateStatus() const;
    /// Mostra a cápsula de verdade, na tela, com a aparência do rascunho
    /// (página Cápsula). Roda `surr --preview` noutro processo: só ele pode
    /// ligar o layer-shell. Uma prévia por vez; fechar a janela não a corta.
    Q_INVOKABLE void previewCapsule(const QString &style, const QString &color, const QString &size,
                                    const QString &position, const QString &theme);

    // Para os outros backends da janela (C++ só).
    Settings *settingsStore() const;
    SecretStore *secretStore() const;
    /// Avisa o daemon que uma credencial mudou (chaves de LLM, prompts).
    void notifyChanged(const QString &message);

Q_SIGNALS:
    void changed();
    void secretsChanged();
    void statusChanged();
    void dirtyChanged();
    void shortcutTextChanged();
    void updateStatusChanged();

private Q_SLOTS:
    /// Resposta do daemon ao refreshShortcut (e porta de entrada da
    /// ferramenta de instantâneos, que não fala com o daemon).
    void setShortcutText(const QString &text);
    /// O estado da atualização em JSON: do sinal do daemon, da resposta ao
    /// pedido inicial e da ferramenta de instantâneos.
    void setUpdateStatus(const QString &json);

private:
    void setStatus(const QString &message);
    /// Empurra o rascunho para o `Settings` e sincroniza o arquivo.
    void applyDraft();
    /// Pede ao daemon que releia o `surrrc`. Sem isto, o que foi aplicado só
    /// valeria no próximo boot: o KConfig dele não percebe a gravação.
    QDBusPendingCall notifyDaemon();
    /// Fecho comum de quem mexe numa credencial: status, aviso ao QML e
    /// aviso ao daemon.
    void secretChanged(const QString &message);
    /// Pede o estado da atualização (na abertura e quando o daemon volta).
    void refreshUpdateStatus();
    /// Chamada sem resposta a um método do `/Control`.
    void callDaemon(const QString &method);

    struct Private;
    Private *d;
};

/// A janela em si: um QQuickView com a interface QML.
class SettingsWindow : public QObject
{
    Q_OBJECT
public:
    /// @p initialPage é o nome de uma página (`transcricao`, `historico`…).
    explicit SettingsWindow(QObject *parent = nullptr, const QString &initialPage = QString());
    ~SettingsWindow() override;
    void show();
    /// Para a ferramenta de instantâneos.
    QQuickView *view() const { return m_view; }

private Q_SLOTS:
    /// Liga (ou desliga) o desfoque do compositor atrás da barra lateral.
    void updateBlur();
    /// Sombra da janela sem moldura: some quando maximizada e se refaz
    /// quando o tema ou a escala da tela mudam.
    void updateShadow();

private:
    QQuickView *m_view = nullptr;
    KWindowShadow *m_shadow = nullptr;
    /// Tema e escala com que os ladrilhos da sombra foram feitos.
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
