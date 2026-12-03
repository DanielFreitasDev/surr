#pragma once

#include "Transaction.h"

namespace surr::helper {

/// Os comandos de verdade: caminho absoluto, ambiente mínimo, sem stdin
/// (um prompt do dpkg leria fim de arquivo, nunca o protocolo) e com prazo.
class ProcessSystem : public System
{
public:
    Result run(const QString &program, const QStringList &args, int timeoutMs) override;
};

/// O protocolo nas linhas do stdin e do stdout, que o pkexec repassa ao
/// supervisor. Cada linha sai com flush; a leitura respeita o prazo.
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
