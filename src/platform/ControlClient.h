#pragma once

#include <QString>

namespace surr::ControlClient {

/// The daemon's bus name. The test instance (`--instance x`) uses
/// `br.com.cepify.Surr.Instance_x`, so it never talks to the real daemon.
QString serviceName(const QString &instance);

/**
 * Runs a control option (`start`, `stop`, `toggle`, `cancel`, `status`)
 * talking to the daemon's `/Control`, and returns the exit code: 0 success,
 * 1 error, 3 the daemon is not running.
 *
 * It never starts a daemon: the message goes with `NoAutoStart`. It needs a
 * `QCoreApplication` already created; it spins its event loop until the reply
 * (no blocking call, as in the rest of the project).
 */
int run(const QString &command, bool postProcess, const QString &instance);

} // namespace surr::ControlClient
