#include "UserHook.h"

#include "SurrDebug.h"

#include <QFileInfo>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

#include <memory>

namespace surr {

UserHook::UserHook(QObject *parent) : QObject(parent) {}
UserHook::~UserHook() = default;

QString UserHook::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/surr/hooks/transcription");
}

void UserHook::setTimeoutMs(int ms) { m_timeoutMs = ms; }

void UserHook::run(const QString &program, const QString &text,
                   std::function<void(const QString &, bool, const QString &)> done)
{
    const QFileInfo fi(program);
    if (!fi.exists() || !fi.isFile() || !fi.isExecutable()) {
        done(text, false, QStringLiteral("gancho ausente ou não executável"));
        return;
    }
    auto *proc = new QProcess(this);
    proc->setProgram(fi.absoluteFilePath());
    proc->setArguments({});
    proc->setProcessChannelMode(QProcess::SeparateChannels);
    auto finishedOnce = std::make_shared<bool>(false);
    auto finish = [proc, text, done, finishedOnce](const QString &result, bool ok, const QString &reason) {
        if (*finishedOnce) {
            return;
        }
        *finishedOnce = true;
        if (!ok) {
            qCWarning(SURR_TEXT) << "gancho falhou:" << reason << "; seguindo com o texto anterior";
        }
        done(ok ? result : text, ok, reason);
        proc->deleteLater();
    };
    auto *timer = new QTimer(proc);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, proc, [proc, finish] {
        proc->kill();
        finish(QString(), false, QStringLiteral("prazo estourado"));
    });
    connect(proc, &QProcess::errorOccurred, proc, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            finish(QString(), false, QStringLiteral("não foi possível iniciar o gancho"));
        }
    });
    connect(proc, &QProcess::finished, proc, [proc, finish](int code, QProcess::ExitStatus status) {
        const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
        if (status != QProcess::NormalExit || code != 0) {
            finish(QString(), false, QStringLiteral("o gancho saiu com código %1").arg(code));
        } else if (out.isEmpty()) {
            finish(QString(), false, QStringLiteral("o gancho devolveu vazio"));
        } else {
            finish(out, true, QString());
        }
    });
    proc->start();
    proc->write(text.toUtf8());
    proc->closeWriteChannel();
    timer->start(m_timeoutMs);
}

} // namespace surr
