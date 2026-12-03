#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QApplication;

namespace surr {

/**
 * O supervisor da atualização (0.9): o processo `surr --update-apply`, que o
 * daemon inicia do próprio binário (o da versão atual) antes de qualquer
 * instalação. Conduz a transação com o ajudante root e decide confirmar ou
 * voltar:
 *
 *  1. inicia `pkexec surr-update-helper apply …` (o diálogo de senha) e
 *     espera o `ready` (tudo conferido do lado do root);
 *  2. pede ao daemon atual que saia depois do ditado em curso e espera o
 *     nome dele sumir do barramento; copia o histórico; manda `install`;
 *  3. com `installed`, confere os arquivos (`surr --version`, autoteste do
 *     motor), sobe o daemon novo e exige `health()` pronto, a versão certa e o
 *     atalho sem falha, e de novo depois de 10 s;
 *  4. só então manda `commit` e avisa "atualizado".
 *
 * Qualquer outra coisa (resposta ruim, prazo, morte do ajudante) leva à
 * volta: o ajudante reinstala a versão anterior, o histórico volta à cópia e o
 * daemon anterior sobe de novo. Se o ajudante morrer sem conseguir voltar, o
 * supervisor chama o `recover` (o mesmo da unidade de boot).
 *
 * A lógica não faz efeito nenhum sozinha: tudo passa pelo `Backend`, que o
 * teste troca por um falso. Nenhuma espera bloqueia: cada passo é uma
 * resposta assíncrona.
 */
class UpdateSupervisor : public QObject
{
    Q_OBJECT
public:
    /// O que o `health()` do daemon disse.
    struct Health {
        bool reachable = false;
        bool ready = false;
        QString version;
        QString shortcut;
        /// O processo que `startDaemon` subiu já saiu: não há mais o que esperar.
        bool exited = false;
    };

    /// O mundo de fora.
    class Backend
    {
    public:
        virtual ~Backend() = default;
        /// `pkexec surr-update-helper` com @p args; linhas e fim voltam por
        /// `helperLine` e `helperFinished`.
        virtual void startHelper(const QStringList &args) = 0;
        virtual void writeToHelper(const QString &line) = 0;
        /// Pede ao daemon que saia; o sumiço do nome volta por `daemonGone`
        /// (na hora, se ele nem estiver rodando).
        virtual void askDaemonToQuit() = 0;
        /// Pede ao daemon que fique (o prazo venceu); resposta por
        /// `daemonQuitCancelled`: verdadeiro se ele confirmou que fica.
        virtual void cancelDaemonQuit() = 0;
        virtual void startDaemon() = 0;
        /// Para o daemon que `startDaemon` subiu e chama @p then quando ele saiu.
        virtual void stopStartedDaemon(std::function<void()> then) = 0;
        /// Resposta por `healthAnswered`.
        virtual void queryHealth() = 0;
        /// `surr --version` e o autoteste do motor; resposta por `filesChecked`.
        virtual void checkInstalledFiles(const QString &expectedVersion) = 0;
        /// Copia o histórico e grava a marca de transação pendente.
        virtual bool snapshotHistory() = 0;
        /// Devolve a cópia, só se a versão nova migrou o banco.
        virtual bool restoreHistory() = 0;
        /// `pkexec surr-update-helper recover`; resposta por `recoverFinished`.
        virtual void runRecover() = 0;
        virtual void notify(const QString &title, const QString &text, bool error) = 0;
        virtual void finish(int exitCode) = 0;
    };

    /// Prazos; o teste encurta.
    struct Timing {
        int quitWaitMs = 5 * 60 * 1000;   ///< o ditado em curso terminar
        int quitCancelGraceMs = 30 * 1000; ///< o daemon que já saía sumir do barramento
        int healthPollMs = 500;
        int healthDeadlineMs = 60 * 1000; ///< o daemon subir e responder
        int probationMs = 10 * 1000;      ///< de pé depois de pronto
        int commitWaitMs = 2 * 60 * 1000;
    };

    /// Códigos de saída do supervisor.
    enum Exit : int { Updated = 0, NothingChanged = 2, Cancelled = 3, RolledBack = 4, Broken = 5 };

    explicit UpdateSupervisor(Backend *backend, QObject *parent = nullptr);
    ~UpdateSupervisor() override;

    void setTiming(const Timing &timing);
    void start(const QString &sourceDir, const QString &from, const QString &to);

    // Entradas que o Backend entrega.
    void helperLine(const QString &line);
    void helperFinished(int exitCode);
    void daemonGone();
    void daemonQuitCancelled(bool stays);
    void healthAnswered(const Health &health);
    void filesChecked(bool ok, const QString &problem);
    void recoverFinished(int exitCode);

    /// A etapa em curso, em texto (log e testes).
    QString step() const;

private:
    void proceedToInstall();
    void rollback(const QString &reason);
    void restartPrevious(int exitCode, const QString &title, const QString &text);
    void finishWith(int exitCode);
    void pollHealth();

    struct Private;
    Private *d;
};

/// `surr --update-apply <pasta> --from <versão> --to <versão>`: monta o
/// backend de verdade e roda o supervisor até o fim. Devolve o código de saída.
int runUpdateSupervisor(QApplication &app, const QString &dir, const QString &from, const QString &to);

} // namespace surr
