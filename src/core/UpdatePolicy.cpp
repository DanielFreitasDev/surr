#include "UpdatePolicy.h"

#include <algorithm>
#include <cmath>

namespace surr::UpdatePolicy {

qint64 nextCheckDelayMs(int consecutiveFailures, double jitter)
{
    qint64 base = kCheckIntervalMs;
    for (int i = 0; i < consecutiveFailures && base < kMaxBackoffMs; ++i) {
        base *= 2;
    }
    base = std::min(base, kMaxBackoffMs);
    const double spread = std::clamp(jitter, -1.0, 1.0) * 0.1;
    return qint64(std::llround(double(base) * (1.0 + spread)));
}

bool shouldNotify(const QString &version, const QString &skippedVersion, const QString &notifiedVersion,
                  const QDateTime &notifiedAt, const QDateTime &now)
{
    if (version.isEmpty() || version == skippedVersion) {
        return false;
    }
    if (version != notifiedVersion || !notifiedAt.isValid()) {
        return true;
    }
    return notifiedAt.msecsTo(now) >= kRenotifyAfterMs;
}

} // namespace surr::UpdatePolicy
