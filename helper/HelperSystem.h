#pragma once

#include "Transaction.h"

namespace surr::helper {

/// The real commands: absolute path, minimal environment, no stdin (a dpkg
/// prompt would read end of file, never the protocol) and with a deadline.
class ProcessSystem : public System
{
public:
    Result run(const QString &program, const QStringList &args, int timeoutMs) override;
};

/// The protocol over the stdin and stdout lines, which pkexec relays to the
/// supervisor. Each line goes out flushed; reading respects the deadline.
class StdioChannel : public Channel
{
public:
    void send(const QString &line) override;
    std::optional<QString> receive(int timeoutMs) override;

private:
    QByteArray m_buffer;
    bool m_closed = false;
};

} // namespace surr::helper
