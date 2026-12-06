#pragma once

#include "TranscriptionResult.h"

#include <QNetworkReply>

class QByteArray;

namespace surr {

/**
 * Turns network/HTTP failures into actionable sentences, translated into the
 * interface language.
 *
 * An actionable sentence says what the user can do. "Error 401" does not;
 * "Groq rejected the API key" does. Technical detail goes in `detail`, which
 * only appears in the debug log.
 */
namespace ProviderErrors {

/// Transport failure (no useful HTTP response).
TranscriptionFailure fromNetworkError(QNetworkReply::NetworkError error,
                                      const QString &qtMessage,
                                      const QString &providerName);

/// Failure with an HTTP status. @p body is used to extract the server's message.
TranscriptionFailure fromHttpStatus(int status,
                                    const QByteArray &body,
                                    const QString &providerName,
                                    int retryAfterSeconds = 0);

/// Extracts the error message from a JSON body in the OpenAI/Groq format.
QString extractServerMessage(const QByteArray &body);

/// True when repeating the same request is safe and may help.
/// Never true for errors that may have been billed.
bool isRetryable(const TranscriptionFailure &failure);

} // namespace ProviderErrors
} // namespace surr
