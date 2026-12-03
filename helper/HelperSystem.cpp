#include "HelperSystem.h"

#include <QDeadlineTimer>
#include <QDir>
#include <QProcess>

#include <cerrno>
#include <cstdio>

#include <csignal>

#include <poll.h>
#include <sys/types.h>
#include <unistd.h>

namespace surr::helper {

System::Result ProcessSystem::run(const QString &program, const QStringList &args, int timeoutMs)
{
    Result result;
    QProcess process;
    // O pkexec já limpa o ambiente; aqui fica só o que o apt e o dpkg usam,
    // com o idioma fixo para as mensagens que vão ao log.
    QProcessEnvironment env;
    env.insert(QStringLiteral("PATH"), QStringLiteral("/usr/sbin:/usr/bin:/sbin:/bin"));
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    env.insert(QStringLiteral("DEBIAN_FRONTEND"), QStringLiteral("noninteractive"));
    env.insert(QStringLiteral("HOME"), QDir::homePath());
    process.setProcessEnvironment(env);
    process.setStandardInputFile(QProcess::nullDevice());
    // Cada comando no próprio grupo de processos: no prazo, o kill vai para o
    // grupo inteiro. Matar só o apt-get deixaria o dpkg filho órfão, segurando
    // a trava do dpkg (achado da revisão).
    process.setChildProcessModifier([] { ::setsid(); });
    process.start(program, args);
    if (!process.waitForStarted(10'000)) {
        result.err = QByteArrayLiteral("não iniciou");
        return result;
    }
    if (!process.waitForFinished(timeoutMs)) {
        if (const qint64 pid = process.processId(); pid > 0) {
            ::kill(-pid_t(pid), SIGKILL);
        }
        process.kill();
        process.waitForFinished(5'000);
        result.timedOut = true;
    }
    result.exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    result.out = process.readAllStandardOutput();
    result.err = process.readAllStandardError();
    return result;
}

void StdioChannel::send(const QString &line)
{
    // SIGPIPE ignorado no main: com o supervisor morto, a escrita só falha.
    const QByteArray bytes = line.toUtf8() + '\n';
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stdout);
    std::fflush(stdout);
}

std::optional<QString> StdioChannel::receive(int timeoutMs)
{
    const QDeadlineTimer deadline(timeoutMs);
    for (;;) {
        const qsizetype newline = m_buffer.indexOf('\n');
        if (newline >= 0) {
            const QByteArray line = m_buffer.left(newline);
            m_buffer.remove(0, newline + 1);
            return QString::fromUtf8(line).trimmed();
        }
        // Linha sem fim ou canal já fechado: não é o supervisor falando.
        if (m_closed || m_buffer.size() > 4096) {
            return std::nullopt;
        }
        const qint64 remaining = deadline.remainingTime();
        if (remaining == 0) {
            return std::nullopt;
        }
        pollfd p{STDIN_FILENO, POLLIN, 0};
        const int ready = ::poll(&p, 1, remaining < 0 ? -1 : int(remaining));
        if (ready < 0 && errno == EINTR) {
            continue;
        }
        if (ready <= 0) {
            return std::nullopt;
        }
        char chunk[512];
        const ssize_t n = ::read(STDIN_FILENO, chunk, sizeof chunk);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            m_closed = true; // fim de arquivo: o supervisor caiu ou fechou
            continue;
        }
        m_buffer.append(chunk, n);
    }
}

} // namespace surr::helper
