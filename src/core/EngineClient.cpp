#include "EngineClient.h"

#include "SurrDebug.h"

#include <QJsonDocument>
#include <QPointer>
#include <QProcess>
#include <QQueue>
#include <QTimer>

namespace surr {

namespace {
/// Time the engine has to exit on its own after its input closes.
constexpr int kStopGraceMs = 3000;
/// A line longer than this is garbage (the largest legitimate reply, that of a
/// one-hour file with segments, stays well below it).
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
    /// We asked for the process to end (stop, deadline): not a crash.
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
        qCWarning(SURR_ENGINE) << "the engine did not answer"
                               << d->current.request.value(QStringLiteral("op")).toString()
                               << "within" << d->current.timeoutMs << "ms; ending the process";
        failCurrent(QStringLiteral("timeout"), QStringLiteral("deadline exceeded"));
        // An engine that did not answer is no good for the next request: it
        // leaves the stage now, and the following request (if any) starts a
        // new process.
        abandonProcess(/*kill=*/true);
        if (!d->queue.isEmpty()) {
            QTimer::singleShot(0, this, &EngineClient::sendNext);
        }
    });
}

EngineClient::~EngineClient()
{
    // Without waiting for the process: the engine exits on its own when it
    // sees its input closed, and dies with its parent anyway (PR_SET_PDEATHSIG).
    if (d->process) {
        // The QProcess outlives the client just long enough for the process to
        // exit: deleting it with the child alive would give a warning and a
        // zombie until the parent ends.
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
    // The arguments changed (another accelerator): the current process is no good anymore.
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
        qCWarning(SURR_ENGINE) << "the engine could not be started:" << d->program;
        failAll(QStringLiteral("not_started"), QStringLiteral("the engine could not be started"));
    });
    connect(proc, &QProcess::finished, this, [this, proc](int exitCode, QProcess::ExitStatus status) {
        if (proc != d->process) {
            return;
        }
        const bool expected = d->expectedExit;
        d->expectedExit = false;
        if (!expected) {
            qCWarning(SURR_ENGINE) << "the engine ended without being asked to; exit code" << exitCode
                                   << (status == QProcess::CrashExit ? "(crash)" : "");
            failCurrent(QStringLiteral("crashed"), QStringLiteral("the engine ended unexpectedly"));
            Q_EMIT crashed();
        } else {
            failCurrent(QStringLiteral("stopped"), QStringLiteral("the engine was shut down"));
        }
        Q_EMIT finished();
        // The queue is not empty: the next request starts a new engine.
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
        failAll(QStringLiteral("not_started"), QStringLiteral("engine path not set"));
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
        qCWarning(SURR_ENGINE) << "engine output without a line break; discarding" << d->buffer.size()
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
            qCWarning(SURR_ENGINE) << "engine line is not JSON; ignored (" << line.size() << "bytes)";
            continue;
        }
        const QJsonObject obj = doc.object();
        const qint64 id = obj.value(QStringLiteral("id")).toInteger(-1);
        if (!d->hasCurrent || id != d->current.id) {
            // Reply to a `cancel` (which jumps the queue) or to a request already
            // given up on at the deadline: it does not close the in-flight request.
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
    // The queue drops first: a queued request must never start after a
    // cancellation.
    while (!d->queue.isEmpty()) {
        Pending p = d->queue.dequeue();
        EngineReply reply;
        reply.code = QStringLiteral("cancelled");
        reply.message = QStringLiteral("cancelled");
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
    failAll(QStringLiteral("stopped"), QStringLiteral("the engine was shut down"));
    abandonProcess(/*kill=*/false);
}

void EngineClient::abandonProcess(bool killNow)
{
    QProcess *proc = d->process;
    if (!proc) {
        return;
    }
    // The process that is leaving stops being "the engine": a request that
    // arrives during the exit starts a new process, instead of writing to a
    // channel that is already closed (measured in the deadline test: without
    // this, the next request went to the dying process and failed with
    // "stopped").
    proc->disconnect(this);
    proc->setParent(nullptr); // lives until it exits, even if the client ends first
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
