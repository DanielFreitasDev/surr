#include "ProviderErrors.h"

#include <KLocalizedString>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

namespace surr::ProviderErrors {

namespace {

/// The proxy's tunnel error comes embedded in Qt's message.
/// Telling the two cases apart matters: "proxy unreachable" and "the proxy
/// answered and refused the destination" call for opposite actions.
const QRegularExpression &tunnelPattern()
{
    static const QRegularExpression re(QStringLiteral("[Tt]unnel.*?(\\d{3})"));
    return re;
}

} // namespace

QString extractServerMessage(const QByteArray &body)
{
    if (body.isEmpty()) {
        return {};
    }
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        // Some blocks (Cloudflare) return short plain text.
        const QString text = QString::fromUtf8(body).trimmed();
        return text.size() <= 200 ? text : QString();
    }

    const QJsonObject root = doc.object();
    const QJsonValue error = root.value(QStringLiteral("error"));
    if (error.isObject()) {
        const QString message = error.toObject().value(QStringLiteral("message")).toString();
        if (!message.isEmpty()) {
            return message;
        }
    }
    if (error.isString()) {
        return error.toString();
    }
    const QString message = root.value(QStringLiteral("message")).toString();
    if (!message.isEmpty()) {
        return message;
    }
    // Deepgram: {"err_code": "INVALID_AUTH", "err_msg": "Invalid credentials."}
    const QString errMsg = root.value(QStringLiteral("err_msg")).toString();
    if (!errMsg.isEmpty()) {
        return errMsg;
    }
    const QJsonValue detail = root.value(QStringLiteral("detail"));
    // ElevenLabs: {"detail": {"status": "invalid_api_key", "message": "…"}}
    if (detail.isObject()) {
        return detail.toObject().value(QStringLiteral("message")).toString();
    }
    // FastAPI validation: {"detail": [{"loc": […], "msg": "…"}]}
    if (detail.isArray()) {
        const QJsonArray list = detail.toArray();
        return list.isEmpty() ? QString() : list.first().toObject().value(QStringLiteral("msg")).toString();
    }
    return detail.toString();
}

TranscriptionFailure fromNetworkError(QNetworkReply::NetworkError error,
                                      const QString &qtMessage,
                                      const QString &providerName)
{
    TranscriptionFailure f;
    f.detail = qtMessage;

    switch (error) {
    case QNetworkReply::OperationCanceledError:
        f.kind = TranscriptionError::Cancelled;
        f.message = i18n("Transcription cancelled.");
        return f;

    case QNetworkReply::TimeoutError:
    case QNetworkReply::ProxyTimeoutError:
        f.kind = TranscriptionError::Timeout;
        f.message = i18n("The transcription service took too long to answer. Try again.");
        return f;

    case QNetworkReply::AuthenticationRequiredError:
        f.kind = TranscriptionError::Authentication;
        f.message = i18n("%1 rejected the authentication. Check the API key.", providerName);
        return f;

    case QNetworkReply::ProxyConnectionRefusedError:
    case QNetworkReply::ProxyNotFoundError:
        f.kind = TranscriptionError::Network;
        f.message = i18n("The configured proxy is unreachable. Check the address in the system's network settings.");
        return f;

    case QNetworkReply::ProxyAuthenticationRequiredError:
        f.kind = TranscriptionError::ProxyRefused;
        f.message = i18n("The proxy required authentication and rejected it.");
        return f;

    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::UnknownProxyError: {
        // The proxy answered: the address is right, the tunnel is what was denied.
        const auto match = tunnelPattern().match(qtMessage);
        f.kind = TranscriptionError::ProxyRefused;
        if (match.hasMatch()) {
            f.message = i18n("The proxy refused the connection to the transcription service (code %1). "
                             "It is usually temporary.",
                             match.captured(1));
        } else {
            f.message = i18n("The proxy refused the connection to the transcription service.");
        }
        return f;
    }

    case QNetworkReply::HostNotFoundError:
        f.kind = TranscriptionError::Network;
        f.message = i18n("Could not resolve the address of the transcription service. Check the connection.");
        return f;

    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::UnknownNetworkError:
        f.kind = TranscriptionError::Network;
        f.message = i18n("Could not reach the transcription service. Check the network connection.");
        return f;

    default:
        f.kind = TranscriptionError::Network;
        f.message = i18n("Network failure while talking to %1.", providerName);
        return f;
    }
}

TranscriptionFailure fromHttpStatus(int status,
                                    const QByteArray &body,
                                    const QString &providerName,
                                    int retryAfterSeconds)
{
    TranscriptionFailure f;
    f.httpStatus = status;
    f.detail = extractServerMessage(body);

    if (status == 401 || status == 403) {
        f.kind = TranscriptionError::Authentication;
        // A 403 with a short body, on an endpoint behind Cloudflare, is usually
        // a bot block by User-Agent — not an invalid key.
        if (status == 403 && f.detail.contains(QStringLiteral("blocked"), Qt::CaseInsensitive)) {
            f.message = i18n("The server blocked the request before it reached the service. "
                             "This is usually anti-bot protection.");
        } else {
            f.message = i18n("%1 rejected the authentication. Check the API key in Settings.", providerName);
        }
        return f;
    }

    if (status == 413) {
        f.kind = TranscriptionError::PayloadTooLarge;
        f.message = i18n("The recording got too large for the service. Dictate in shorter bursts.");
        return f;
    }

    if (status == 429) {
        f.kind = TranscriptionError::RateLimited;
        f.retryAfterSeconds = retryAfterSeconds;
        f.message = retryAfterSeconds > 0
            ? i18n("Usage limit reached. Try again in %1 s.", retryAfterSeconds)
            : i18n("The service's usage limit was reached. Wait a moment.");
        return f;
    }

    if (status >= 500) {
        f.kind = TranscriptionError::ServerError;
        f.message = i18n("The transcription service is unstable (error %1). Try again in a moment.", status);
        return f;
    }

    if (status >= 400) {
        f.kind = TranscriptionError::BadRequest;
        f.message = f.detail.isEmpty()
            ? i18n("%1 rejected the request (error %2).", providerName, status)
            : i18n("%1 rejected the request: %2", providerName, f.detail);
        return f;
    }

    f.kind = TranscriptionError::MalformedResponse;
    f.message = i18n("Unexpected response from the transcription service.");
    return f;
}

bool isRetryable(const TranscriptionFailure &failure)
{
    // A 5xx or a timeout may have been processed and billed on the other side.
    // Retrying automatically would risk a double charge, so only a transport
    // that was clearly never established is considered safe.
    switch (failure.kind) {
    case TranscriptionError::Network:
    case TranscriptionError::ProxyRefused:
        return true;
    default:
        return false;
    }
}

} // namespace surr::ProviderErrors
