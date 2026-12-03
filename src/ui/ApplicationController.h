#pragma once

#include <QObject>
#include <QString>

namespace surr {

struct TextContext;
struct PostProcessConfig;

/**
 * Liga todas as peças. Não implementa política própria: a máquina de estados
 * decide, e este objeto executa e reporta.
 *
 * Regra que atravessa o arquivo: **nada de event loop aninhado na thread
 * principal**. Toda chamada ao portal é assíncrona, e é isso que garante que
 * `Activated` e `Deactivated` cheguem na ordem em que aconteceram.
 *
 * Exportado no barramento em `/Control` (`br.com.cepify.Surr.Control`). Os
 * métodos e sinais da 0.2 seguem o Apêndice F.3 do plano; **nenhum sinal
 * carrega texto ditado** — quem precisa do texto lê o histórico.
 */
class ApplicationController : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "br.com.cepify.Surr.Control")
public:
    struct Options {
        /// Instância de teste: outro nome no barramento, refúgio de chaves em
        /// arquivo, sem bandeja. Vazio = o daemon de verdade.
        QString instance;
        /// Sem portal: nem atalho, nem sessão de colagem, nem registro de
        /// app-id. Só faz sentido com `instance`.
        bool noPortal = false;
    };

    explicit ApplicationController(const Options &options, QObject *parent = nullptr);
    explicit ApplicationController(QObject *parent = nullptr);
    ~ApplicationController() override;

    /// Sobe tudo. Retorna false se algo essencial faltar.
    bool start();

public Q_SLOTS:
    void openSettings();
    /// As Configurações abertas direto numa página (`historico`, `arquivo`).
    void openSettingsPage(const QString &page);
    void shutdown();

    // Expostos no barramento para o processo `--settings`, que não pode
    // manter a sessão do portal: ela morreria junto com aquela janela.
    Q_SCRIPTABLE void authorizePaste();
    Q_SCRIPTABLE void configureShortcut();
    Q_SCRIPTABLE QString triggerDescription() const;
    /// Relê o `surrrc` e repassa os valores às peças já montadas.
    ///
    /// Chamado pelo processo `--settings` quando o usuário clica em Aplicar
    /// ou OK. Sem isto a mudança só valeria no próximo boot: o KConfig deste
    /// processo não percebe que outro gravou o arquivo.
    Q_SCRIPTABLE void reloadSettings();

    // --- 0.2: controle externo (linha de comando, scripts, atalho do KDE) ---
    Q_SCRIPTABLE void startDictation(bool postProcess);
    Q_SCRIPTABLE void stopDictation();
    Q_SCRIPTABLE void toggleDictation(bool postProcess);
    Q_SCRIPTABLE void cancelDictation();
    /// Uma linha: estado, serviço ativo e modelo local (carregado ou ocioso).
    Q_SCRIPTABLE QString status() const;

    // --- 0.2: modelos locais (quem baixa é o daemon, para o download
    // sobreviver ao fechamento da janela) ---
    Q_SCRIPTABLE void downloadModel(const QString &id);
    Q_SCRIPTABLE void cancelModelDownload(const QString &id);
    Q_SCRIPTABLE void deleteModel(const QString &id);
    /// JSON: `{"<id>": "<absent|downloading|verifying|ready|corrupt>", ...}`.
    Q_SCRIPTABLE QString modelStates() const;

    // --- 0.6: o modelo de pós-processamento do surr (o daemon baixa e o
    // instala no Ollama em @p ollamaUrl, o endereço do rascunho da janela) ---
    Q_SCRIPTABLE void installPostProcessModel(const QString &id, const QString &ollamaUrl);
    Q_SCRIPTABLE void cancelPostProcessModel(const QString &id);
    /// JSON: `{"<id>": {"state": "<idle|checking|downloading|sending|creating|done|failed>",
    /// "message": "..."}}`.
    Q_SCRIPTABLE QString postProcessModelStates() const;

    // --- 0.2: histórico ---
    Q_SCRIPTABLE void setHistoryPaused(bool paused);
    Q_SCRIPTABLE void copyLastTranscription();

    // --- 0.9: atualização ---
    /// A versão deste processo ("0.9.0").
    Q_SCRIPTABLE QString version() const;
    /// JSON: `{"version": "...", "ready": bool, "shortcut": "pending|bound|failed|off"}`.
    /// O supervisor da atualização só confirma a versão nova com `ready` e o
    /// atalho que não falhou.
    Q_SCRIPTABLE QString health() const;
    Q_SCRIPTABLE void checkForUpdates();
    /// JSON estável do `UpdateManager` (state, available, canInstall…).
    Q_SCRIPTABLE QString updateStatus() const;
    Q_SCRIPTABLE void installUpdate();
    Q_SCRIPTABLE void skipUpdate();
    /// Chamado pelo supervisor da atualização: sai assim que o ditado em
    /// curso terminar (ou já, se não houver), pelo mesmo caminho do "Sair".
    Q_SCRIPTABLE void quitForUpdate();
    /// O supervisor desistiu de esperar: o pedido de saída cai. Falso se o
    /// daemon já está saindo.
    Q_SCRIPTABLE bool cancelQuitForUpdate();

Q_SIGNALS:
    /// Estado do ciclo, em texto estável (`idle`, `recording`, `analyzing`,
    /// `transcribing`, `refining`, `delivering`).
    Q_SCRIPTABLE void stateChanged(const QString &state);
    /// Fim de um ciclo: `delivered`, `copied`, `no_speech`, `too_short`,
    /// `cancelled` ou `failed`. Sem texto.
    Q_SCRIPTABLE void cycleFinished(qulonglong runId, const QString &result);
    Q_SCRIPTABLE void modelDownloadProgress(const QString &id, qlonglong received, qlonglong total);
    Q_SCRIPTABLE void modelStateChanged(const QString &id, const QString &state);
    /// Bytes da etapa em curso: o download e, depois, o envio ao Ollama.
    Q_SCRIPTABLE void postProcessModelProgress(const QString &id, qlonglong done, qlonglong total);
    Q_SCRIPTABLE void postProcessModelStateChanged(const QString &id, const QString &state, const QString &message);
    Q_SCRIPTABLE void historyChanged();
    /// 0.9: o estado da atualização mudou (o mesmo JSON de `updateStatus`).
    Q_SCRIPTABLE void updateStatusChanged(const QString &json);

private:
    /// Remove o WAV temporário do ciclo, salvo em modo de depuração.
    void cleanupAudio();
    /// Empurra para as peças os valores que elas guardam em cópia. Usado na
    /// partida e no reloadSettings, para os dois caminhos não divergirem.
    void applyLiveSettings();
    /// O mesmo para as credenciais: o provider guarda a chave em cópia, e
    /// quem a grava é o processo `--settings`. Também vale para os dois
    /// caminhos.
    void applySecrets();
    /// Escolhe o provider ativo pelo que está configurado e atualiza a bandeja.
    void selectActiveProvider();
    void wireMachine();
    void wireProviders();
    void wirePortal();
    void wireModels();
    void finishCycle(quint64 runId, const QString &result);
    /// O histórico está ligado, aberto, gravável e não pausado.
    bool historyActive() const;
    /// O contexto das etapas de texto, lido do surrrc a cada ciclo.
    TextContext textContext() const;
    /// A configuração do pós-processamento, com a chave lida do KWallet agora.
    PostProcessConfig postProcessConfig() const;
    /// Grava o ciclo em curso no histórico (uma vez por ciclo): `ok` antes
    /// da entrega, `failed` e `no_speech` com o áudio. Nunca derruba o ditado.
    void record(const QString &status, const QString &finalText);

    struct Private;
    Private *d;
};

} // namespace surr
