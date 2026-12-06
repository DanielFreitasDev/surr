#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace surr {

/// Normalized reply from `surr-engine`.
struct EngineReply {
    bool ok = false;
    /// Stable code on error: the engine's own (`model_not_found`, `out_of_memory`,
    /// `backend`, `cancelled`…) and the client's: `timeout`, `crashed`,
    /// `not_started`, `stopped`.
    QString code;
    QString message; ///< Technical text, for the log only.
    QJsonObject data;
};

/**
 * Client of the local engine, which runs as a separate process (`surr-engine`).
 *
 * Everything is asynchronous, through `QProcess` and signals: the daemon's main
 * thread never waits for the engine. Rules the design guarantees:
 *
 *  - **One request at a time.** The following ones wait in a queue on this
 *    side; only `cancel` jumps the queue, because the engine serves it on a
 *    thread of its own.
 *  - **Every request has a deadline.** When it expires, the process is killed
 *    (an engine that does not answer cannot be trusted with the next request)
 *    and the request fails with `timeout`. The next one starts a new process.
 *  - **A crash blocks no one:** the in-flight request and the queued ones fail
 *    with `crashed`; the next request restarts the engine.
 *  - **Garbage on the output is ignored:** a line that is not JSON, or whose id
 *    is not the in-flight request's, closes no request. If the right reply
 *    never comes, the deadline applies.
 *
 * The engine's error output is forwarded to the log at debug level: by the
 * protocol's contract it only holds technical text.
 */
class EngineClient : public QObject
{
    Q_OBJECT
public:
    using Callback = std::function<void(const EngineReply &)>;

    explicit EngineClient(QObject *parent = nullptr);
    ~EngineClient() override;

    void setProgram(const QString &program);
    QString program() const;
    /// Process arguments. Changing them while the engine is running restarts it
    /// on the next request (this is how the accelerator is switched: the backend
    /// mask is fixed when the engine starts).
    void setArguments(const QStringList &arguments);
    QStringList arguments() const;

    bool isRunning() const;
    /// There is a request in flight or in the queue.
    bool isBusy() const;

    /// Sends @p request (without the `id`, which is added here). @p done is
    /// called exactly once, always, on the main thread.
    void request(const QJsonObject &request, int timeoutMs, Callback done);

    /// Interrupts the in-flight request (the engine answers `cancelled`) and
    /// discards the queue, which fails with `cancelled`.
    void cancel();

    /// Shuts the engine down: closes its input (it exits on its own) and kills
    /// it if it has not exited within 3 s. Pending requests fail with
    /// `stopped`. It is the guaranteed way to give the VRAM back.
    void stop();

Q_SIGNALS:
    /// The process died without having been told to stop.
    void crashed();
    /// The process ended (by `stop()`, deadline or crash).
    void finished();

private:
    void ensureStarted();
    void sendNext();
    void failCurrent(const QString &code, const QString &message);
    void failAll(const QString &code, const QString &message);
    void onReadyRead();
    /// Lets go of the current process (which ends on its own or by force) and emits `finished`.
    void abandonProcess(bool killNow);

    struct Private;
    Private *d;
};

} // namespace surr
