#pragma once

#include <QDateTime>
#include <QString>

namespace surr::UpdatePolicy {

/// Two minutes after startup: away from the warm-up of the portal and the engine.
constexpr qint64 kFirstCheckDelayMs = 2 * 60 * 1000;
/// One hour between checks (Daniel's request). It is the safe minimum: Sparkle,
/// the standard macOS updater, does not check at a shorter interval either,
/// and dozens of machines behind the same IP still stay far from any GitHub
/// limit.
constexpr qint64 kCheckIntervalMs = 60 * 60 * 1000;
/// Ceiling of the wait after consecutive failures (no network, GitHub down).
constexpr qint64 kMaxBackoffMs = 4 * 60 * 60 * 1000;
/// The same version notifies at most twice a day (Daniel's request).
constexpr qint64 kRenotifyAfterMs = 12 * 60 * 60 * 1000;

/**
 * Wait until the next check: 1 h, doubling with each consecutive failure up to
 * 4 h, with ±10 % variation (@p jitter from −1 to 1). The variation spreads
 * out the requests of machines turned on at the same time.
 */
qint64 nextCheckDelayMs(int consecutiveFailures, double jitter);

/**
 * Notify now that @p version is available? No, if the user skipped that
 * version; no, if the same one was notified less than 12 h ago. A version
 * different from the last one notified notifies immediately.
 */
bool shouldNotify(const QString &version, const QString &skippedVersion, const QString &notifiedVersion,
                  const QDateTime &notifiedAt, const QDateTime &now);

} // namespace surr::UpdatePolicy
