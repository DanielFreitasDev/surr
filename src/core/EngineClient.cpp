#include "EngineClient.h"

#include "SurrDebug.h"

#include <QJsonDocument>
#include <QPointer>
#include <QProcess>
#include <QQueue>
#include <QTimer>

namespace surr {

namespace {
/// Tempo que o motor tem para sair sozinho depois de a entrada fechar.
constexpr int kStopGraceMs = 3000;
/// Uma linha maior que isto é lixo (a maior resposta legítima, a de um arquivo
/// de uma hora com segmentos, fica bem abaixo).
constexpr qsizetype kMaxLineBytes = 32 * 1024 * 1024;

struct Pending {
    qint64 id = 0;
    QJsonObject request;
    int timeoutMs = 0;
    EngineClient::Callback done;
};
} // namespace

struct EngineClient::Private {
    QString program;
    QStringList arguments;
    QStringList runningArguments;
    QProcess *process = nullptr;
    QTimer *deadline = nullptr;
    QByteArray buffer;
    qint64 nextId = 1;
    bool hasCurrent = false;
    Pending current;
    QQueue<Pending> queue;
    /// O fim do processo foi pedido por nós (stop, prazo): não é crash.
    bool expectedExit = false;
};

EngineClient::EngineClient(QObject *parent) : QObject(parent), d(new Private)
{
    d->deadline = new QTimer(this);
    d->deadline->setSingleShot(true);
    connect(d->deadline, &QTimer::timeout, this, [this] {
        if (!d->hasCurrent) {
            return;
        }
        qCWarning(SURR_ENGINE) << "o motor não respondeu a"
                               << d->current.request.value(QStringLiteral("op")).toString()
                               << "em" << d->current.timeoutMs << "ms; encerrando o processo";
        failCurrent(QStringLiteral("timeout"), QStringLiteral("prazo estourado"));
        // Um motor que não respondeu não serve para o próximo pedido: sai de
        // cena agora, e o pedido seguinte (se houver) sobe um processo novo.
        abandonProcess(/*kill=*/true);
        if (!d->queue.isEmpty()) {
            QTimer::singleShot(0, this, &EngineClient::sendNext);
        }
    });
}

EngineClient::~EngineClient()
{
    // Sem esperar o processo: o motor sai sozinho ao ver a entrada fechar, e
    // morre junto com o pai de qualquer forma (PR_SET_PDEATHSIG).
    if (d->process) {
        // O QProcess sobrevive ao cliente só o bastante para o processo sair:
        // apagá-lo com o filho vivo daria aviso e um zumbi até o fim do pai.
        QProcess *proc = d->process;
        proc->disconnect(this);
        proc->setParent(nullptr);
        QObject::connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
        proc->closeWriteChannel();
        proc->kill();
    }
    delete d;
}

void EngineClient::setProgram(const QString &program) { d->program = program; }
QString EngineClient::program() const { return d->program; }
void EngineClient::setArguments(const QStringList &arguments) { d->arguments = arguments; }
QStringList EngineClient::arguments() const { return d->arguments; }

bool EngineClient::isRunning() const
{
    return d->process && d->process->state() != QProcess::NotRunning;
}

bool EngineClient::isBusy() const { return d->hasCurrent || !d->queue.isEmpty(); }

void EngineClient::request(const QJsonObject &request, int timeoutMs, Callback done)
{
    Pending p;
    p.id = d->nextId++;
    p.request = request;
    p.request.insert(QStringLiteral("id"), p.id);
    p.timeoutMs = timeoutMs;
    p.done = std::move(done);
    d->queue.enqueue(std::move(p));
    sendNext();
}

void EngineClient::ensureStarted()
{
    // Argumentos mudaram (outro acelerador): o processo atual não serve mais.
    if (isRunning() && d->runningArguments != d->arguments && !d->hasCurrent) {
        abandonProcess(/*kill=*/false);
    }
    if (isRunning()) {
        return;
    }
    if (d->process) {
        d->process->disconnect(this);
        d->process->deleteLater();
    }
    d->buffer.clear();
    d->expectedExit = false;
    auto *proc = new QProcess(this);
    d->process = proc;
    d->runningArguments = d->arguments;
    proc->setProgram(d->program);
    proc->setArguments(d->arguments);
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, &QProcess::readyReadStandardOutput, this, &EngineClient::onReadyRead);
    connect(proc, &QProcess::readyReadStandardError, this, [proc] {
        const QList<QByteArray> lines = proc->readAllStandardError().split('\n');
        for (const QByteArray &line : lines) {
            if (!line.trimmed().isEmpty()) {
                qCDebug(SURR_ENGINE).noquote() << QString::fromUtf8(line.trimmed());
            }
        }
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || proc != d->process) {
            return;
        }
        qCWarning(SURR_ENGINE) << "o motor não pôde ser iniciado:" << d->program;
        failAll(QStringLiteral("not_started"), QStringLiteral("o motor não pôde ser iniciado"));
    });
    connect(proc, &QProcess::finished, this, [this, proc](int exitCode, QProcess::ExitStatus status) {
        if (proc != d->process) {
            return;
        }
        const bool expected = d->expectedExit;
        d->expectedExit = false;
        if (!expected) {
            qCWarning(SURR_ENGINE) << "o motor terminou sem ser pedido; código" << exitCode
                                   << (status == QProcess::CrashExit ? "(crash)" : "");
            failCurrent(QStringLiteral("crashed"), QStringLiteral("o motor terminou inesperadamente"));
            Q_EMIT crashed();
        } else {
            failCurrent(QStringLiteral("stopped"), QStringLiteral("o motor foi encerrado"));
        }
        Q_EMIT finished();
        // Sobrou fila: o próximo pedido sobe um motor novo.
        if (!d->queue.isEmpty()) {
            QTimer::singleShot(0, this, &EngineClient::sendNext);
        }
    });

    proc->start();
}

void EngineClient::sendNext()
{
    if (d->hasCurrent || d->queue.isEmpty()) {
        return;
    }
    if (d->program.isEmpty()) {
        failAll(QStringLiteral("not_started"), QStringLiteral("caminho do motor não definido"));
        return;
    }
    ensureStarted();
    if (!d->process) {
        return;
    }
    d->current = d->queue.dequeue();
    d->hasCurrent = true;
    QByteArray line = QJsonDocument(d->current.request).toJson(QJsonDocument::Compact);
    line.append('\n');
    d->process->write(line);
    d->deadline->start(qMax(1, d->current.timeoutMs));
}

void EngineClient::onReadyRead()
{
    if (!d->process) {
        return;
    }
    d->buffer.append(d->process->readAllStandardOutput());
    if (d->buffer.size() > kMaxLineBytes && !d->buffer.contains('\n')) {
        qCWarning(SURR_ENGINE) << "saída do motor sem quebra de linha; descartando" << d->buffer.size()
                               << "bytes";
        d->buffer.clear();
        return;
    }
    qsizetype nl;
    while ((nl = d->buffer.indexOf('\n')) >= 0) {
        const QByteArray line = d->buffer.left(nl);
        d->buffer.remove(0, nl + 1);
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
        if (!doc.isObject()) {
            qCWarning(SURR_ENGINE) << "linha do motor não é JSON; ignorada (" << line.size() << "bytes)";
            continue;
        }
        const QJsonObject obj = doc.object();
        const qint64 id = obj.value(QStringLiteral("id")).toInteger(-1);
        if (!d->hasCurrent || id != d->current.id) {
            // Resposta de um `cancel` (que fura a fila) ou de um pedido já
            // dado por perdido no prazo: não fecha o pedido em voo.
            continue;
        }
        d->deadline->stop();
        EngineReply reply;
        reply.ok = obj.value(QStringLiteral("ok")).toBool();
        const QJsonObject error = obj.value(QStringLiteral("error")).toObject();
        reply.code = error.value(QStringLiteral("code")).toString();
        reply.message = error.value(QStringLiteral("message")).toString();
        if (!reply.ok && reply.code.isEmpty()) {
            reply.code = QStringLiteral("internal");
        }
        reply.data = obj;
        Callback done = std::move(d->current.done);
        d->hasCurrent = false;
        d->current = Pending();
        QPointer<EngineClient> guard(this);
        if (done) {
            done(reply);
        }
        if (!guard) {
            return;
        }
        sendNext();
    }
}

void EngineClient::failCurrent(const QString &code, const QString &message)
{
    if (!d->hasCurrent) {
        return;
    }
    d->deadline->stop();
    Callback done = std::move(d->current.done);
    d->hasCurrent = false;
    d->current = Pending();
    EngineReply reply;
    reply.code = code;
    reply.message = message;
    if (done) {
        done(reply);
    }
}

void EngineClient::failAll(const QString &code, const QString &message)
{
    QPointer<EngineClient> guard(this);
    failCurrent(code, message);
    while (guard && !d->queue.isEmpty()) {
        Pending p = d->queue.dequeue();
        EngineReply reply;
        reply.code = code;
        reply.message = message;
        if (p.done) {
            p.done(reply);
        }
    }
}

void EngineClient::cancel()
{
    // A fila cai primeiro: um pedido enfileirado nunca deve começar depois
    // de um cancelamento.
    while (!d->queue.isEmpty()) {
        Pending p = d->queue.dequeue();
        EngineReply reply;
        reply.code = QStringLiteral("cancelled");
        reply.message = QStringLiteral("cancelado");
        if (p.done) {
            p.done(reply);
        }
    }
    if (d->hasCurrent && isRunning()) {
        const QJsonObject req{{QStringLiteral("op"), QStringLiteral("cancel")},
                              {QStringLiteral("id"), d->nextId++}};
        QByteArray line = QJsonDocument(req).toJson(QJsonDocument::Compact);
        line.append('\n');
        d->process->write(line);
    }
}

void EngineClient::stop()
{
    if (!isRunning()) {
        return;
    }
    failAll(QStringLiteral("stopped"), QStringLiteral("o motor foi encerrado"));
    abandonProcess(/*kill=*/false);
}

void EngineClient::abandonProcess(bool killNow)
{
    QProcess *proc = d->process;
    if (!proc) {
        return;
    }
    // O processo que está saindo deixa de ser "o motor": um pedido que chegue
    // durante a saída sobe um processo novo, em vez de escrever num canal já
    // fechado (medido no teste do prazo: sem isto, o pedido seguinte ia para o
    // processo moribundo e falhava com "stopped").
    proc->disconnect(this);
    proc->setParent(nullptr); // vive até sair, mesmo que o cliente acabe antes
    d->process = nullptr;
    d->buffer.clear();
    QObject::connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
    proc->closeWriteChannel();
    if (killNow) {
        proc->kill();
    } else {
        QPointer<QProcess> guard(proc);
        QTimer::singleShot(kStopGraceMs, this, [guard] {
            if (guard && guard->state() != QProcess::NotRunning) {
                guard->kill();
            }
        });
    }
    Q_EMIT finished();
}

} // namespace surr
