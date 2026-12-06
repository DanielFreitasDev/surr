#pragma once

#include <QString>

namespace surr::PortalPaths {

/**
 * Path of the Request object the portal will create for a call.
 *
 * The client must predict it because the `Response` signal may be emitted
 * before the call returns. Anyone who only connects after receiving the
 * handle misses the signal — and D-Bus does not keep signals for match rules
 * created later, so the application waits forever.
 *
 * Format: /org/freedesktop/portal/desktop/request/<SENDER>/<TOKEN>
 * where SENDER is the unique bus name without the leading ':' and with the
 * '.' replaced by '_'  (":1.234" → "1_234").
 */
QString requestPath(const QString &uniqueBusName, const QString &handleToken);

/// Same name transformation, exposed for testing.
QString sanitizeBusName(const QString &uniqueBusName);

/// Generates a unique token that is valid as an object path element.
QString makeToken(const char *prefix);

} // namespace surr::PortalPaths
