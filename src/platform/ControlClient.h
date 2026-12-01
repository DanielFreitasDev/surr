#pragma once

#include <QString>

namespace surr::ControlClient {

/// Nome do daemon no barramento. A instância de teste (`--instance x`) usa
/// `br.com.cepify.Surr.Instance_x`, para nunca conversar com o daemon real.
QString serviceName(const QString &instance);

/**
 * Executa uma opção de controle (`start`, `stop`, `toggle`, `cancel`,
 * `status`) falando com `/Control` do daemon, e devolve o código de saída:
 * 0 sucesso, 1 erro, 3 o daemon não está rodando.
 *
 * Nunca sobe um daemon: a mensagem vai com `NoAutoStart`. Precisa de um
 * `QCoreApplication` já criado; gira o event loop dele até a resposta (sem
 * chamada bloqueante, como no resto do projeto).
 */
int run(const QString &command, bool postProcess, const QString &instance);

} // namespace surr::ControlClient
