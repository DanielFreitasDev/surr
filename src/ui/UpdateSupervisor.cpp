#include "UpdateSupervisor.h"

#include "EnginePaths.h"
#include "HistoryStore.h"
#include "Notifications.h"
#include "UpdateManager.h"
#include "ReleaseManifest.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <KNotification>

#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>

#include <cerrno>
#include <csignal>

#include <sys/types.h>

namespace surr {

namespace {

const QString kDaemonService = QStringLiteral("br.com.cepify.Surr");
const QString kSupervisorService = QStringLiteral("br.com.cepify.Surr.Updater");
const QString kPkexec = QStringLiteral("/usr/bin/pkexec");

/// O código de erro do ajudante, numa frase para a notificação.
QString helperProblem(const QString &code, const QString &detail)
{
    if (code == QLatin1String("signature")) {
        return QStringLiteral("A assinatura da versão nova não confere.");
    }
    if (code == QLatin1String("package")) {
        return QStringLiteral("O pacote baixado não é o que foi publicado.");
    }
    if (code == QLatin1String("manifest")) {
        return QStringLiteral("O manifesto da versão nova não confere.");
    }
    if (code == QLatin1String("source")) {
        return QStringLiteral("Os arquivos baixados não puderam ser lidos.");
    }
    if (code == QLatin1String("simulate")) {
        return QStringLiteral("O sistema não consegue instalar a versão nova agora (dependências).");
    }
    if (code == QLatin1String("not-installed")) {
        return QStringLiteral("A versão instalada mudou desde a verificação.");
    }
    if (code == QLatin1String("busy")) {
        return QStringLiteral("Outra atualização do Surr está em andamento.");
    }
    if (code == QLatin1String("recovery-failed")) {
        return QStringLiteral("Uma atualização anterior ainda não foi desfeita; reinicie o computador e tente de novo.");
    }
    if (code.isEmpty()) {
        return QStringLiteral("A atualização não pôde começar.");
    }
    return QStringLiteral("A atualização falhou (%1%2).")
        .arg(code, detail.isEmpty() ? QString() : QStringLiteral(": ") + detail);
}

} // namespace

struct UpdateSupervisor::Private {
    enum class Step {
        Idle,
        Authorizing, ///< o pkexec e a preparação do ajudante
        WaitingOld,  ///< o daemon atual saindo
        Cancelling,
        Installing,
        CheckingFiles,
        StartingNew,
        Probation,
        Committing,
        RollingBack,
        Recovering,
        Restarting, ///< o daemon anterior subindo de novo
        Done,
    };
    Backend *backend = nullptr;
    Timing timing;
    Step step = Step::Idle;
    QString dir;
    QString from;
    QString to;
    QString errorCode;
    QString errorDetail;
    QString rollbackReason;
    QString cancelReason;
    bool daemonGoneSeen = false;
    bool newDaemonStarted = false;
    int pendingExit = 0;
    QString pendingTitle;
    QString pendingText;
    QElapsedTimer clock;
    QTimer *quitTimer = nullptr;
    QTimer *graceTimer = nullptr;
    QTimer *pollTimer = nullptr;
    QTimer *probationTimer = nullptr;
    QTimer *commitTimer = nullptr;

    QString newVersion() const { return ReleaseFormat::upstreamVersion(to); }
    QString oldVersion() const { return ReleaseFormat::upstreamVersion(from); }
};

UpdateSupervisor::UpdateSupervisor(Backend *backend, QObject *parent)
    : QObject(parent)
    , d(new Private)
{
    d->backend = backend;
    auto makeTimer = [this] {
        auto *t = new QTimer(this);
        t->setSingleShot(true);
        return t;
    };
    d->quitTimer = makeTimer();
    d->graceTimer = makeTimer();
    d->pollTimer = makeTimer();
    d->probationTimer = makeTimer();
    d->commitTimer = makeTimer();

    connect(d->quitTimer, &QTimer::timeout, this, [this] {
        if (d->step != Private::Step::WaitingOld) {
            return;
        }
        // O ditado não terminou a tempo. Antes de cancelar, o daemon tem de
        // confirmar que fica: com o pedido de saída de pé, ele sairia no fim do
        // ditado sem ninguém para subi-lo (achado da revisão).
        qCInfo(SURR_APP) << "supervisor: o daemon não saiu a tempo; pedindo que fique";
        d->backend->cancelDaemonQuit();
    });
    connect(d->graceTimer, &QTimer::timeout, this, [this] {
        if (d->step != Private::Step::WaitingOld) {
            return;
        }
        // Disse que não fica, mas também não saiu: nada foi instalado; a marca
        // de quem sumir depois é o daemonGone, no cancelamento.
        d->cancelReason = QStringLiteral("O Surr não respondeu ao pedido para reiniciar.");
        d->step = Private::Step::Cancelling;
        d->backend->writeToHelper(QStringLiteral("cancel"));
    });
    connect(d->pollTimer, &QTimer::timeout, this, &UpdateSupervisor::pollHealth);
    connect(d->probationTimer, &QTimer::timeout, this, [this] {
        if (d->step == Private::Step::Probation) {
            d->backend->queryHealth();
        }
    });
    connect(d->commitTimer, &QTimer::timeout, this, [this] {
        if (d->step != Private::Step::Committing) {
            return;
        }
        // A confirmação é milissegundos. Se o ajudante travou depois do
        // "commit", a versão nova já está de pé e conferida; o diário, se
        // sobrou, a unidade de boot resolve.
        // Sem a confirmação do ajudante, "atualizado" seria uma promessa: o
        // diário pode ter ficado em "installed", e o boot voltaria em silêncio.
        qCWarning(SURR_APP) << "supervisor: o ajudante não terminou a confirmação";
        d->backend->notify(QStringLiteral("Atualização sem confirmação final"),
                           QStringLiteral("A versão %1 está rodando, mas o instalador não confirmou o fim. Se o "
                                          "computador reiniciar antes de você atualizar de novo, ele volta para a versão %2.")
                               .arg(d->newVersion(), d->oldVersion()),
                           true);
        finishWith(Broken);
    });
}

UpdateSupervisor::~UpdateSupervisor() { delete d; }

void UpdateSupervisor::setTiming(const Timing &timing) { d->timing = timing; }

QString UpdateSupervisor::step() const
{
    switch (d->step) {
    case Private::Step::Idle:
        return QStringLiteral("idle");
    case Private::Step::Authorizing:
        return QStringLiteral("authorizing");
    case Private::Step::WaitingOld:
        return QStringLiteral("waiting-old");
    case Private::Step::Cancelling:
        return QStringLiteral("cancelling");
    case Private::Step::Installing:
        return QStringLiteral("installing");
    case Private::Step::CheckingFiles:
        return QStringLiteral("checking-files");
    case Private::Step::StartingNew:
        return QStringLiteral("starting-new");
    case Private::Step::Probation:
        return QStringLiteral("probation");
    case Private::Step::Committing:
        return QStringLiteral("committing");
    case Private::Step::RollingBack:
        return QStringLiteral("rolling-back");
    case Private::Step::Recovering:
        return QStringLiteral("recovering");
    case Private::Step::Restarting:
        return QStringLiteral("restarting");
    case Private::Step::Done:
        return QStringLiteral("done");
    }
    return {};
}

void UpdateSupervisor::start(const QString &sourceDir, const QString &from, const QString &to)
{
    d->dir = sourceDir;
    d->from = from;
    d->to = to;
    d->step = Private::Step::Authorizing;
    qCInfo(SURR_APP) << "supervisor: atualizando de" << from << "para" << to;
    d->backend->notify(QStringLiteral("Atualizando o Surr"),
                       QStringLiteral("Versão %1. Confirme com a senha de administrador; o Surr reinicia sozinho no fim.")
                           .arg(d->newVersion()),
                       false);
    d->backend->startHelper({QStringLiteral("apply"), QStringLiteral("--source"), sourceDir, QStringLiteral("--from"), from,
                             QStringLiteral("--to"), to});
}

void UpdateSupervisor::helperLine(const QString &line)
{
    qCInfo(SURR_APP) << "ajudante:" << line;
    if (line == QLatin1String("ready")) {
        if (d->step == Private::Step::Authorizing) {
            // Tudo conferido do lado do root. Só agora o daemon atual sai.
            d->step = Private::Step::WaitingOld;
            d->quitTimer->start(d->timing.quitWaitMs);
            d->backend->askDaemonToQuit();
        }
    } else if (line.startsWith(QLatin1String("installed "))) {
        if (d->step == Private::Step::Installing) {
            d->step = Private::Step::CheckingFiles;
            d->backend->checkInstalledFiles(d->newVersion());
        }
    } else if (line.startsWith(QLatin1String("error "))) {
        d->errorCode = line.section(QLatin1Char(' '), 1, 1);
        d->errorDetail = line.section(QLatin1Char(' '), 2);
    }
    // "stage …" e "done …" ficam só no log: o fim decide pelo código de saída.
}

void UpdateSupervisor::daemonGone()
{
    d->daemonGoneSeen = true;
    if (d->step == Private::Step::WaitingOld) {
        d->quitTimer->stop();
        d->graceTimer->stop();
        proceedToInstall();
    }
}

void UpdateSupervisor::daemonQuitCancelled(bool stays)
{
    if (d->step != Private::Step::WaitingOld) {
        return;
    }
    if (stays) {
        // Ele confirmou que fica: nada foi instalado, e fica para depois.
        d->cancelReason = QStringLiteral("O ditado em curso não terminou a tempo; tente de novo depois.");
        d->step = Private::Step::Cancelling;
        d->backend->writeToHelper(QStringLiteral("cancel"));
        return;
    }
    // Já estava saindo (ou saiu): a atualização segue quando o nome sumir.
    d->graceTimer->start(d->timing.quitCancelGraceMs);
}

void UpdateSupervisor::proceedToInstall()
{
    if (!d->backend->snapshotHistory()) {
        // Sem a cópia, a volta não garantiria o histórico: não instala.
        d->cancelReason = QStringLiteral("Não foi possível copiar o histórico antes de instalar.");
        d->step = Private::Step::Cancelling;
        d->backend->writeToHelper(QStringLiteral("cancel"));
        return;
    }
    d->step = Private::Step::Installing;
    d->backend->writeToHelper(QStringLiteral("install"));
}

void UpdateSupervisor::filesChecked(bool ok, const QString &problem)
{
    if (d->step != Private::Step::CheckingFiles) {
        return;
    }
    if (!ok) {
        rollback(problem);
        return;
    }
    d->step = Private::Step::StartingNew;
    d->newDaemonStarted = true;
    d->backend->startDaemon();
    d->clock.start();
    d->pollTimer->start(d->timing.healthPollMs);
}

void UpdateSupervisor::pollHealth()
{
    if (d->step == Private::Step::StartingNew || d->step == Private::Step::Restarting) {
        d->backend->queryHealth();
    }
}

void UpdateSupervisor::healthAnswered(const Health &h)
{
    const bool good = h.reachable && h.ready && h.version == d->newVersion() && h.shortcut != QLatin1String("failed");
    switch (d->step) {
    case Private::Step::StartingNew:
        if (good) {
            // Pronto; agora precisa continuar de pé.
            d->step = Private::Step::Probation;
            d->probationTimer->start(d->timing.probationMs);
        } else if (h.reachable && h.ready && h.shortcut == QLatin1String("failed")) {
            rollback(QStringLiteral("O atalho do Surr novo não foi registrado."));
        } else if (h.reachable && h.ready && h.version != d->newVersion()) {
            rollback(QStringLiteral("O Surr que subiu diz ser a versão %1.").arg(h.version));
        } else if (!h.reachable && h.exited) {
            // O processo que subiu já saiu: esperar o prazo só deixaria a pessoa
            // um minuto sem ditado. Na prova humana (2026-12-03), a 0.8.95
            // quebrada de propósito morreu em milissegundos e a volta esperou
            // os 60 s inteiros.
            rollback(QStringLiteral("O Surr novo fechou logo ao abrir."));
        } else if (d->clock.elapsed() >= d->timing.healthDeadlineMs) {
            rollback(QStringLiteral("O Surr novo não respondeu a tempo."));
        } else {
            d->pollTimer->start(d->timing.healthPollMs);
        }
        return;
    case Private::Step::Probation:
        if (good) {
            d->step = Private::Step::Committing;
            d->commitTimer->start(d->timing.commitWaitMs);
            d->backend->writeToHelper(QStringLiteral("commit"));
        } else {
            rollback(QStringLiteral("O Surr novo parou nos primeiros segundos."));
        }
        return;
    case Private::Step::Restarting:
        // O anterior que fechou logo ao abrir também não tem o que esperar.
        if ((h.reachable && h.ready) || h.exited || d->clock.elapsed() >= d->timing.healthDeadlineMs) {
            QString text = d->pendingText;
            if (!(h.reachable && h.ready)) {
                text += QStringLiteral(" Se o Surr não aparecer na bandeja, abra-o pelo menu.");
            }
            d->backend->notify(d->pendingTitle, text, true);
            finishWith(d->pendingExit);
        } else {
            d->pollTimer->start(d->timing.healthPollMs);
        }
        return;
    default:
        return;
    }
}

void UpdateSupervisor::rollback(const QString &reason)
{
    qCWarning(SURR_APP) << "supervisor: voltando à versão anterior:" << reason;
    d->rollbackReason = reason;
    d->pollTimer->stop();
    d->probationTimer->stop();
    d->commitTimer->stop();
    d->step = Private::Step::RollingBack;
    auto send = [this] { d->backend->writeToHelper(QStringLiteral("rollback")); };
    // O daemon novo sai antes de os arquivos dele serem trocados.
    if (d->newDaemonStarted) {
        d->newDaemonStarted = false;
        d->backend->stopStartedDaemon(send);
    } else {
        send();
    }
}

void UpdateSupervisor::restartPrevious(int exitCode, const QString &title, const QString &text)
{
    d->pendingExit = exitCode;
    d->pendingTitle = title;
    d->pendingText = text;
    d->step = Private::Step::Restarting;
    d->backend->startDaemon();
    d->clock.restart();
    d->pollTimer->start(d->timing.healthPollMs);
}

void UpdateSupervisor::helperFinished(int exitCode)
{
    qCInfo(SURR_APP) << "supervisor: o ajudante saiu com" << exitCode << "na etapa" << step();
    const QString back = QStringLiteral(" O Surr voltou para a versão %1.").arg(d->oldVersion());
    auto rolledBack = [this, back] {
        // Dados como estavam quando o daemon anterior saiu.
        d->backend->restoreHistory();
        const QString reason = !d->rollbackReason.isEmpty() ? d->rollbackReason
            : d->errorCode.isEmpty()                         ? QStringLiteral("A instalação da versão nova falhou.")
                                                             : helperProblem(d->errorCode, d->errorDetail);
        restartPrevious(RolledBack, QStringLiteral("A atualização não deu certo"), reason + back);
    };
    auto broken = [this] {
        d->backend->notify(QStringLiteral("A atualização ficou pela metade"),
                           QStringLiteral("O computador volta sozinho para a versão %1 no próximo boot. Se o Surr "
                                          "não funcionar até lá, reinicie o computador.")
                               .arg(d->oldVersion()),
                           true);
        d->backend->startDaemon();
        finishWith(Broken);
    };
    auto recover = [this] {
        d->step = Private::Step::Recovering;
        d->backend->runRecover();
    };

    switch (d->step) {
    case Private::Step::Authorizing:
        // Nada mudou, e o daemon atual nunca saiu.
        if (exitCode == 126 || exitCode == 127) {
            d->backend->notify(QStringLiteral("Atualização cancelada"),
                               QStringLiteral("A senha de administrador não foi confirmada. O Surr continua na versão %1.")
                                   .arg(d->oldVersion()),
                               false);
            finishWith(Cancelled);
        } else {
            d->backend->notify(QStringLiteral("A atualização não começou"),
                               helperProblem(d->errorCode, d->errorDetail)
                                   + QStringLiteral(" O Surr continua na versão %1.").arg(d->oldVersion()),
                               true);
            finishWith(NothingChanged);
        }
        return;
    case Private::Step::WaitingOld:
    case Private::Step::Cancelling: {
        d->quitTimer->stop();
        const QString text = (d->cancelReason.isEmpty() ? helperProblem(d->errorCode, d->errorDetail) : d->cancelReason)
            + QStringLiteral(" O Surr continua na versão %1.").arg(d->oldVersion());
        if (d->daemonGoneSeen) {
            // O daemon já tinha saído: nada foi instalado, ele só sobe de novo.
            restartPrevious(Cancelled, QStringLiteral("Atualização adiada"), text);
        } else {
            d->backend->notify(QStringLiteral("Atualização adiada"), text, false);
            finishWith(Cancelled);
        }
        return;
    }
    case Private::Step::Installing:
    case Private::Step::RollingBack:
        if (exitCode == 4) {
            rolledBack();
        } else if (exitCode == 5) {
            broken();
        } else {
            recover(); // morreu sem desfazer: o recover desfaz agora
        }
        return;
    case Private::Step::CheckingFiles:
    case Private::Step::StartingNew:
    case Private::Step::Probation:
        // O ajudante morreu antes da confirmação: ninguém está segurando a volta.
        d->pollTimer->stop();
        d->probationTimer->stop();
        d->rollbackReason = QStringLiteral("O instalador parou antes de confirmar a versão nova.");
        if (d->newDaemonStarted) {
            d->newDaemonStarted = false;
            d->backend->stopStartedDaemon(recover);
        } else {
            recover();
        }
        return;
    case Private::Step::Committing:
        d->commitTimer->stop();
        if (exitCode == 0) {
            qCInfo(SURR_APP) << "supervisor: atualizado para" << d->to;
            d->backend->notify(QStringLiteral("Surr atualizado"),
                               QStringLiteral("Agora você está na versão %1.").arg(d->newVersion()), false);
            finishWith(Updated);
            return;
        }
        // Não confirmou: o daemon novo sai e a volta segue o caminho de sempre.
        d->rollbackReason = QStringLiteral("A confirmação da versão nova falhou.");
        d->newDaemonStarted = false;
        d->backend->stopStartedDaemon([this, exitCode, rolledBack, broken, recover] {
            if (exitCode == 4) {
                rolledBack();
            } else if (exitCode == 5) {
                broken();
            } else {
                recover();
            }
        });
        return;
    default:
        return;
    }
}

void UpdateSupervisor::recoverFinished(int exitCode)
{
    if (d->step != Private::Step::Recovering) {
        return;
    }
    if (exitCode == 0) {
        d->backend->restoreHistory();
        const QString reason =
            d->rollbackReason.isEmpty() ? QStringLiteral("A instalação da versão nova falhou.") : d->rollbackReason;
        restartPrevious(RolledBack, QStringLiteral("A atualização não deu certo"),
                        reason + QStringLiteral(" O Surr voltou para a versão %1.").arg(d->oldVersion()));
        return;
    }
    d->backend->notify(QStringLiteral("A atualização ficou pela metade"),
                       QStringLiteral("O computador volta sozinho para a versão %1 no próximo boot. Se o Surr "
                                      "não funcionar até lá, reinicie o computador.")
                           .arg(d->oldVersion()),
                       true);
    d->backend->startDaemon();
    finishWith(Broken);
}

void UpdateSupervisor::finishWith(int exitCode)
{
    d->step = Private::Step::Done;
    d->quitTimer->stop();
    d->graceTimer->stop();
    d->pollTimer->stop();
    d->probationTimer->stop();
    d->commitTimer->stop();
    d->backend->finish(exitCode);
}

// ---------------------------------------------------------------------------
// O backend de verdade.
// ---------------------------------------------------------------------------

namespace {

class RealBackend : public QObject, public UpdateSupervisor::Backend
{
public:
    RealBackend(const QString &dir, const QString &from, const QString &to)
        : m_dir(dir)
        , m_from(from)
        , m_to(to)
    {
    }
    void setSupervisor(UpdateSupervisor *supervisor) { m_supervisor = supervisor; }

    void startHelper(const QStringList &args) override
    {
        m_helper = new QProcess(this);
        m_helper->setProgram(kPkexec);
        m_helper->setArguments(QStringList{QStringLiteral(SURR_UPDATE_HELPER_INSTALLED)} + args);
        connect(m_helper, &QProcess::readyReadStandardOutput, this, [this] {
            m_buffer += m_helper->readAllStandardOutput();
            deliverLines();
        });
        connect(m_helper, &QProcess::readyReadStandardError, this, [this] {
            for (const QByteArray &line : m_helper->readAllStandardError().split('\n')) {
                if (!line.trimmed().isEmpty()) {
                    qCInfo(SURR_APP) << "ajudante:" << QString::fromUtf8(line.trimmed());
                }
            }
        });
        connect(m_helper, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
            m_buffer += m_helper->readAllStandardOutput();
            if (!m_buffer.isEmpty() && !m_buffer.endsWith('\n')) {
                m_buffer += '\n';
            }
            deliverLines();
            m_supervisor->helperFinished(status == QProcess::NormalExit ? exitCode : -1);
        });
        connect(m_helper, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                m_supervisor->helperFinished(127);
            }
        });
        m_helper->start();
    }

    void writeToHelper(const QString &line) override
    {
        if (m_helper && m_helper->state() == QProcess::Running) {
            m_helper->write(line.toUtf8() + '\n');
        }
    }

    void askDaemonToQuit() override
    {
        // O vigia nasce antes do pedido: o sumiço do nome não escapa.
        auto *watcher = new QDBusServiceWatcher(kDaemonService, QDBusConnection::sessionBus(),
                                                QDBusServiceWatcher::WatchForUnregistration, this);
        connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { m_supervisor->daemonGone(); });
        QDBusMessage call = QDBusMessage::createMethodCall(kDaemonService, QStringLiteral("/Control"),
                                                           QStringLiteral("br.com.cepify.Surr.Control"),
                                                           QStringLiteral("quitForUpdate"));
        call.setAutoStartService(false);
        auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusMessage reply = w->reply();
            if (reply.type() == QDBusMessage::ErrorMessage) {
                const QString name = reply.errorName();
                // Sem daemon rodando: nada a esperar.
                if (name == QLatin1String("org.freedesktop.DBus.Error.ServiceUnknown")
                    || name == QLatin1String("org.freedesktop.DBus.Error.NameHasNoOwner")) {
                    m_supervisor->daemonGone();
                } else {
                    // Outro erro: o prazo de espera cancela a atualização.
                    qCWarning(SURR_APP) << "supervisor: o daemon recusou o pedido de saída:" << name;
                }
            }
        });
    }

    void cancelDaemonQuit() override
    {
        QDBusMessage call = QDBusMessage::createMethodCall(kDaemonService, QStringLiteral("/Control"),
                                                           QStringLiteral("br.com.cepify.Surr.Control"),
                                                           QStringLiteral("cancelQuitForUpdate"));
        call.setAutoStartService(false);
        auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusPendingReply<bool> reply = *w;
            m_supervisor->daemonQuitCancelled(!reply.isError() && reply.value());
        });
    }

    void startDaemon() override
    {
        // O executável do pacote, pelo caminho: depois de instalar ou voltar,
        // é a versão que estiver ali.
        qint64 pid = 0;
        if (QProcess::startDetached(QStringLiteral(SURR_UPDATE_PACKAGED_BINARY), {}, QString(), &pid)) {
            m_daemonPid = pid;
        } else {
            qCWarning(SURR_APP) << "supervisor: o daemon não pôde ser iniciado";
        }
    }

    void stopStartedDaemon(std::function<void()> then) override
    {
        const qint64 pid = m_daemonPid;
        m_daemonPid = 0;
        if (pid <= 0) {
            then();
            return;
        }
        ::kill(pid_t(pid), SIGTERM);
        auto *clock = new QElapsedTimer;
        clock->start();
        auto *timer = new QTimer(this);
        timer->setInterval(100);
        connect(timer, &QTimer::timeout, this, [timer, clock, pid, then] {
            const bool gone = ::kill(pid_t(pid), 0) != 0 && errno == ESRCH;
            if (!gone && clock->elapsed() < 3000) {
                return;
            }
            if (!gone) {
                ::kill(pid_t(pid), SIGKILL);
            }
            timer->stop();
            timer->deleteLater();
            delete clock;
            then();
        });
        timer->start();
    }

    void queryHealth() override
    {
        QDBusMessage call = QDBusMessage::createMethodCall(kDaemonService, QStringLiteral("/Control"),
                                                           QStringLiteral("br.com.cepify.Surr.Control"),
                                                           QStringLiteral("health"));
        call.setAutoStartService(false);
        auto *pending = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 2000), this);
        connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            UpdateSupervisor::Health h;
            // O daemon que subimos não é nosso filho (o startDetached o entrega
            // ao init), então a pergunta é se o PID ainda existe.
            h.exited = m_daemonPid > 0 && ::kill(pid_t(m_daemonPid), 0) != 0 && errno == ESRCH;
            const QDBusPendingReply<QString> reply = *w;
            if (!reply.isError()) {
                const QJsonObject o = QJsonDocument::fromJson(reply.value().toUtf8()).object();
                h.reachable = true;
                h.ready = o.value(QLatin1String("ready")).toBool();
                h.version = o.value(QLatin1String("version")).toString();
                h.shortcut = o.value(QLatin1String("shortcut")).toString();
            }
            m_supervisor->healthAnswered(h);
        });
    }

    void checkInstalledFiles(const QString &expectedVersion) override
    {
        // 1. O binário instalado diz a versão nova (sem tocar no compositor).
        auto *version = new QProcess(this);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        version->setProcessEnvironment(env);
        connect(version, &QProcess::finished, this, [this, version, expectedVersion](int code, QProcess::ExitStatus st) {
            version->deleteLater();
            const QString said = QString::fromUtf8(version->readAllStandardOutput()).trimmed();
            if (st != QProcess::NormalExit || code != 0 || said != QStringLiteral("Surr ") + expectedVersion) {
                m_supervisor->filesChecked(false, QStringLiteral("O Surr instalado não diz a versão %1 (\"%2\").")
                                                      .arg(expectedVersion, said));
                return;
            }
            // 2. O motor instalado separa fala de silêncio com o clipe do pacote.
            auto *engine = new QProcess(this);
            connect(engine, &QProcess::finished, this, [this, engine](int code, QProcess::ExitStatus st) {
                engine->deleteLater();
                const bool ok = st == QProcess::NormalExit && code == 0;
                m_supervisor->filesChecked(ok, ok ? QString() : QStringLiteral("O autoteste do motor da versão nova falhou."));
            });
            connect(engine, &QProcess::errorOccurred, this, [this, engine](QProcess::ProcessError e) {
                if (e == QProcess::FailedToStart) {
                    engine->deleteLater();
                    m_supervisor->filesChecked(false, QStringLiteral("O motor da versão nova não pôde ser executado."));
                }
            });
            QTimer::singleShot(90'000, engine, [engine] { engine->kill(); });
            engine->start(EnginePaths::engine(), {QStringLiteral("--accelerator"), QStringLiteral("cpu"),
                                                   QStringLiteral("--selftest"), EnginePaths::sampleClip()});
        });
        connect(version, &QProcess::errorOccurred, this, [this, version](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) {
                version->deleteLater();
                m_supervisor->filesChecked(false, QStringLiteral("O Surr instalado não pôde ser executado."));
            }
        });
        QTimer::singleShot(20'000, version, [version] { version->kill(); });
        version->start(QStringLiteral(SURR_UPDATE_PACKAGED_BINARY), {QStringLiteral("--version")});
    }

    bool snapshotHistory() override
    {
        const QString from = HistoryStore::defaultDirectory();
        const QString to = m_dir + QStringLiteral("/historico");
        QDir(to).removeRecursively();
        if (!QDir().mkpath(to)) {
            return false;
        }
        for (const QString &name : historyFiles()) {
            const QString source = from + QLatin1Char('/') + name;
            if (QFileInfo::exists(source) && !QFile::copy(source, to + QLatin1Char('/') + name)) {
                return false;
            }
        }
        // A marca de transação pendente: se tudo parar daqui em diante (o boot
        // desfaz a instalação), o daemon que subir depois devolve o histórico e
        // avisa. O PID diz ao daemon novo que a troca ainda está em andamento.
        const QJsonObject marker{{QStringLiteral("from"), m_from},
                                 {QStringLiteral("to"), m_to},
                                 {QStringLiteral("snapshot"), to},
                                 {QStringLiteral("supervisorPid"), QCoreApplication::applicationPid()}};
        QFile file(UpdateManager::pendingMarkerPath());
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)
            || file.write(QJsonDocument(marker).toJson(QJsonDocument::Compact)) < 0) {
            return false;
        }
        m_snapshot = true;
        return true;
    }

    bool restoreHistory() override
    {
        if (!m_snapshot) {
            return true;
        }
        // Só se a versão nova migrou o banco: a anterior o abriria só para
        // leitura (HistoryStore::open). Sem migração, o que foi ditado na
        // versão nova antes da volta fica (D9 do plano; achado da revisão).
        const QString db = HistoryStore::defaultDirectory() + QLatin1Char('/') + HistoryStore::databaseFileName();
        if (HistoryStore::schemaVersionAt(db) <= HistoryStore::kSchemaVersion) {
            return true;
        }
        const bool ok = UpdateManager::restoreHistorySnapshot(m_dir + QStringLiteral("/historico"));
        qCInfo(SURR_APP) << "supervisor: o histórico migrado voltou à cópia de antes da troca:" << ok;
        return ok;
    }

    void runRecover() override
    {
        auto *recover = new QProcess(this);
        connect(recover, &QProcess::finished, this, [this, recover](int code, QProcess::ExitStatus st) {
            recover->deleteLater();
            m_supervisor->recoverFinished(st == QProcess::NormalExit ? code : -1);
        });
        connect(recover, &QProcess::errorOccurred, this, [this, recover](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) {
                recover->deleteLater();
                m_supervisor->recoverFinished(127);
            }
        });
        recover->start(kPkexec, {QStringLiteral(SURR_UPDATE_HELPER_INSTALLED), QStringLiteral("recover")});
    }

    void notify(const QString &title, const QString &text, bool error) override
    {
        auto *n = newNotification(error ? NotificationEvent::Error : NotificationEvent::Notice);
        n->setTitle(title);
        n->setText(text);
        n->setIconName(error ? QStringLiteral("dialog-error") : QStringLiteral("system-software-update"));
        n->sendEvent();
    }

    void finish(int exitCode) override
    {
        // A pasta da atualização (os .deb e a cópia do histórico, que tem texto
        // ditado) e a marca saem, salvo quando a volta ficou pela metade: aí o
        // daemon que subir depois do boot ainda precisa delas.
        if (exitCode != UpdateSupervisor::Broken) {
            QFile::remove(UpdateManager::pendingMarkerPath());
            if (QFileInfo(m_dir).path() == UpdateManager::cacheRoot()) {
                QDir(m_dir).removeRecursively();
            }
        }
        // A notificação vai pelo D-Bus de forma assíncrona: sair na hora a
        // descartaria (docs/learning/gotcha-dbus-assincrono-morre-na-saida.md).
        QTimer::singleShot(2000, qApp, [exitCode] { QCoreApplication::exit(exitCode); });
    }

private:
    static QStringList historyFiles()
    {
        return {QStringLiteral("history.sqlite3"), QStringLiteral("history.sqlite3-wal"),
                QStringLiteral("history.sqlite3-shm")};
    }

    void deliverLines()
    {
        for (qsizetype newline = m_buffer.indexOf('\n'); newline >= 0; newline = m_buffer.indexOf('\n')) {
            const QString line = QString::fromUtf8(m_buffer.left(newline)).trimmed();
            m_buffer.remove(0, newline + 1);
            if (!line.isEmpty()) {
                m_supervisor->helperLine(line);
            }
        }
    }

    UpdateSupervisor *m_supervisor = nullptr;
    QString m_dir;
    QString m_from;
    QString m_to;
    QPointer<QProcess> m_helper;
    QByteArray m_buffer;
    qint64 m_daemonPid = 0;
    bool m_snapshot = false;
};

} // namespace

int runUpdateSupervisor(QApplication &app, const QString &dir, const QString &from, const QString &to)
{
    // Um supervisor de cada vez: o nome no barramento é a trava.
    if (!QDBusConnection::sessionBus().registerService(kSupervisorService)) {
        qCWarning(SURR_APP) << "supervisor: já há uma atualização em andamento";
        return UpdateSupervisor::Cancelled;
    }
    if (!ReleaseFormat::isValidVersion(from) || !ReleaseFormat::isValidVersion(to) || !QDir::isAbsolutePath(dir)) {
        qCWarning(SURR_APP) << "supervisor: pedido inválido";
        return UpdateSupervisor::NothingChanged;
    }
    RealBackend backend(dir, from, to);
    UpdateSupervisor supervisor(&backend);
    backend.setSupervisor(&supervisor);
    supervisor.start(dir, from, to);
    return app.exec();
}

} // namespace surr
