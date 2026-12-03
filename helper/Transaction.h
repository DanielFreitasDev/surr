#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>

#include <sys/types.h>

namespace surr::helper {

/// Códigos de saída do ajudante; o supervisor escolhe a mensagem por eles.
/// O `pkexec` usa 126 (diálogo de senha fechado) e 127 (sem autorização).
enum Exit : int {
    ExitDone = 0,           ///< atualizado e confirmado, ou `recover` sem pendência
    ExitUsage = 2,          ///< pedido ou pré-condição inválidos; nada mudou
    ExitCancelled = 3,      ///< cancelado antes de instalar; nada mudou
    ExitRolledBack = 4,     ///< falhou depois de começar e voltou à versão anterior
    ExitRollbackFailed = 5, ///< a volta também falhou: o diário fica para o boot
    ExitRecoveryFailed = 6, ///< uma transação anterior não se desfez; nada novo começa
    ExitNotRoot = 10,
    /// Só nos testes: o processo "morreu" no ponto marcado, sem desfazer nada.
    ExitSimulatedCrash = 99,
};

/// Os comandos do sistema. Real no ajudante, falso no teste.
class System
{
public:
    struct Result {
        int exitCode = -1;
        QByteArray out;
        QByteArray err;
        bool timedOut = false;
    };
    virtual ~System() = default;
    /// Roda @p program até o fim ou até o prazo, sem stdin e com ambiente mínimo.
    virtual Result run(const QString &program, const QStringList &args, int timeoutMs) = 0;
};

/// A conversa com o supervisor: linhas no stdout e no stdin, que o pkexec
/// repassa. Real no ajudante, falso no teste.
class Channel
{
public:
    virtual ~Channel() = default;
    virtual void send(const QString &line) = 0;
    /// A próxima linha. Vazio em fim de arquivo (o supervisor caiu) ou prazo.
    virtual std::optional<QString> receive(int timeoutMs) = 0;
};

struct Config {
    /// Diário e cópias da transação. No pacote, `/var/lib/surr/atualizacao`.
    QString stateDir;
    QString keyring;
    QStringList trustedFingerprints;
    QString gpgv = QStringLiteral("/usr/bin/gpgv");
    QString aptGet = QStringLiteral("/usr/bin/apt-get");
    QString dpkg = QStringLiteral("/usr/bin/dpkg");
    QString dpkgQuery = QStringLiteral("/usr/bin/dpkg-query");
    QString dpkgDeb = QStringLiteral("/usr/bin/dpkg-deb");
    /// Espera pelo `install` e pelo `commit`. Sem resposta, cancela ou volta.
    int commandTimeoutMs = 10 * 60 * 1000;
};

struct ApplyRequest {
    /// Pasta do usuário com novo.json(.sig), novo.deb, anterior.json(.sig) e
    /// anterior.deb, todos dele (`PKEXEC_UID`).
    QString sourceDir;
    QString from; ///< versão Debian instalada, que é a da volta
    QString to;   ///< versão Debian nova
    uid_t owner = 0;
};

/**
 * Uma atualização do pacote surr, tudo ou nada.
 *
 * Preparar (copiar para a pasta do root, conferir assinatura, soma, campos e
 * versões, simular o apt) → `ready` → esperar `install` → instalar e conferir
 * → `installed` → esperar `commit` → confirmar. Qualquer falha depois de
 * começar a instalar, `rollback`, fim do stdin ou prazo levam à volta: o
 * `.deb` anterior, conferido do mesmo jeito, com `--allow-downgrades`.
 *
 * Cada passo grava o estado no diário (`transacao.json`, por rename depois de
 * fsync) antes de mexer no sistema: se o processo morrer ou a energia cair,
 * `recover()` sabe o que desfazer. É ele que a unidade de boot chama.
 */
class Transaction
{
public:
    Transaction(Config config, System &system, Channel &channel);

    int apply(const ApplyRequest &request);
    /// Desfaz uma transação pendente, se houver. Idempotente.
    int recover();

    /// Nome do diário dentro de `stateDir`.
    static QString journalName() { return QStringLiteral("transacao.json"); }

    /// Só nos testes: `apply` para logo depois de gravar este estado no diário
    /// (ou de a instalação falhar, em "install-failed"), como se o processo
    /// tivesse morrido ali. É o que prova que `recover` desfaz cada caso.
    void setCrashPointForTesting(const QString &stage) { m_crashPoint = stage; }

private:
    bool crashHere(const QString &stage) const { return !m_crashPoint.isEmpty() && m_crashPoint == stage; }
    int recoverLocked();
    bool prepareStateDir(QString *error);
    std::optional<QJsonObject> readJournal(QString *error) const;
    bool writeJournal(const QJsonObject &journal, QString *error);
    void removeJournalAndDir(const QString &dir);
    bool copyFromUser(const QString &source, const QString &dest, qint64 maxBytes, uid_t owner, QString *error);
    bool verifyPair(const QString &dir, const QString &prefix, const QString &expectedVersion, QString *error);
    QString installedVersion(QString *status = nullptr);
    QString architecture();
    bool installAndCheck(const QString &deb, const QString &expectedVersion, bool downgrade, QString *error);
    /// O .deb da volta é o que foi conferido: soma do diário e campos do pacote.
    bool verifyRollbackPackage(const QJsonObject &journal, QString *error);
    /// Volta à @p from com o `anterior.deb` de @p dir. Mantém o diário se falhar.
    bool rollback(QJsonObject journal, const QString &reason, QString *error);
    int failBeforeInstall(const QString &dir, const QString &code, const QString &message);
    void log(const QString &message) const;

    Config m_config;
    System &m_system;
    Channel &m_channel;
    QString m_crashPoint;
};

} // namespace surr::helper
