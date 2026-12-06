#include "CloudProvider.h"

#include "LlmClient.h"
#include "ProviderErrors.h"
#include "SurrDebug.h"
#include "surr_config.h"

#include <KLocalizedString>

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>


namespace surr {

namespace {
constexpr int kDefaultTimeoutMs = 90'000;
constexpr int kListTimeoutMs = 15'000;
/// Past this, the `prompt` makes OpenAI refuse the whole request.
constexpr int kPromptMaxChars = 1000;

using Profile = TranscriptionProfile;

QHttpPart textPart(const QString &name, const QString &value)
{
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QVariant(QStringLiteral("form-data; name=\"%1\"").arg(name)));
    part.setBody(value.toUtf8());
    return part;
}

/// Never starts with "OpenAI/": Cloudflare's anti-bot protection matches that
/// prefix and returns 403 before the request reaches the server (the USO.md of
/// the own server marks this as mandatory).
QByteArray userAgent()
{
    return QByteArrayLiteral("surr/") + QByteArrayLiteral(SURR_VERSION_STRING);
}

QNetworkRequest requestFor(const QUrl &url, const Profile &p, const QString &key)
{
    QNetworkRequest req(url);
    if (!key.isEmpty()) {
        switch (p.auth) {
        case Profile::Auth::Bearer:
            req.setRawHeader("Authorization", "Bearer " + key.toUtf8());
            break;
        case Profile::Auth::Token:
            req.setRawHeader("Authorization", "Token " + key.toUtf8());
            break;
        case Profile::Auth::Header:
            req.setRawHeader(p.authHeader, key.toUtf8());
            break;
        }
    }
    req.setRawHeader("User-Agent", userAgent());
    for (const auto &[name, value] : p.headers) {
        req.setRawHeader(name, value);
    }
    // Same origin only: the header with the key does not follow a redirect to
    // another host (the LlmClient rule since the 0.2 review).
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    return req;
}

/// The Vocabulary as `prompt`. The trailing period is not decoration: measured
/// on Groq with "GETRAN", prompt "GETRAN" returned "GTRAN", prompt "GETRAN."
/// got it right. Even so it is only a nudge; the TextReplacer guarantees it on
/// the way back.
QString promptText(QString text)
{
    text = text.trimmed();
    if (!text.isEmpty() && !text.endsWith(QLatin1Char('.'))) {
        text.append(QLatin1Char('.'));
    }
    return text.left(kPromptMaxChars);
}

/// URL parameters, one by one: `QUrlQuery` would let the "+" in "C++" through
/// raw, and Deepgram reads "+" as a space.
QString queryItem(const QString &name, const QString &value)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(name) + '=' + QUrl::toPercentEncoding(value));
}
} // namespace

struct CloudProvider::Private {
    Profile profile;
    QNetworkAccessManager *nam = nullptr;
    /// No proxy, for the local computer; created on first use.
    QNetworkAccessManager *direct = nullptr;
    QString apiKey;
    QString baseUrl;
    QUrl endpointOverride;
    QString model;
    QString vocabularyText;
    QStringList vocabularyTerms;
    int timeoutMs = kDefaultTimeoutMs;

    QNetworkReply *reply = nullptr;
    QTimer *timeout = nullptr;
    QElapsedTimer clock;
    /// What was requested: the response is read by the request's dialect and
    /// recorded with the request's provider, even if the daemon reconfigures
    /// in the middle.
    Profile::Dialect sentDialect = Profile::Dialect::Multipart;
    QString sentId;
    QString sentName;
    QString sentModel;
    qint64 audioBytes = 0;
};

CloudProvider::CloudProvider(const TranscriptionProfile &profile, QNetworkAccessManager *nam, QObject *parent)
    : ITranscriptionProvider(parent), d(new Private)
{
    d->profile = profile;
    d->nam = nam;
    d->timeout = new QTimer(this);
    d->timeout->setSingleShot(true);
    connect(d->timeout, &QTimer::timeout, this, [this] {
        if (d->reply) {
            // `abort()` produces OperationCanceledError; mark it first so the
            // handler knows it was a timeout, not a cancellation.
            qCInfo(SURR_NET) << "request aborted by timeout";
            d->reply->setProperty("surrTimedOut", true);
            d->reply->abort();
        }
    });
}

CloudProvider::~CloudProvider()
{
    cleanup();
    delete d;
}

void CloudProvider::setProfile(const TranscriptionProfile &profile) { d->profile = profile; }
const TranscriptionProfile &CloudProvider::profile() const { return d->profile; }

void CloudProvider::setApiKey(const QString &key) { d->apiKey = key.trimmed(); }
bool CloudProvider::hasApiKey() const { return !d->apiKey.isEmpty(); }

void CloudProvider::setBaseUrl(const QString &baseUrl) { d->baseUrl = normalizeBaseUrl(baseUrl); }
QString CloudProvider::baseUrl() const { return d->baseUrl; }

void CloudProvider::setEndpoint(const QUrl &url) { d->endpointOverride = url; }
QUrl CloudProvider::endpoint() const
{
    return d->endpointOverride.isValid() ? d->endpointOverride : endpointFor(d->profile, d->baseUrl);
}

void CloudProvider::setModel(const QString &model) { d->model = model.trimmed(); }
QString CloudProvider::model() const { return d->model.isEmpty() ? d->profile.defaultModel : d->model; }

void CloudProvider::setVocabulary(const QString &text, const QStringList &terms)
{
    d->vocabularyText = text.trimmed();
    d->vocabularyTerms = terms;
}

void CloudProvider::setTimeoutMs(int ms) { d->timeoutMs = qMax(1000, ms); }

QString CloudProvider::id() const { return d->profile.id; }
QString CloudProvider::displayName() const { return d->profile.displayName(); }
qint64 CloudProvider::maxUploadBytes() const { return d->profile.maxUploadBytes; }
bool CloudProvider::isBusy() const { return d->reply != nullptr; }
bool CloudProvider::isConfigured() const { return configurationProblem().isEmpty(); }

QString CloudProvider::configurationProblem() const
{
    const QUrl url = endpoint();
    if (d->profile.custom && !d->endpointOverride.isValid() && d->baseUrl.isEmpty()) {
        return i18n("The server address is missing.");
    }
    if (!url.isValid() || url.host().isEmpty()) {
        return i18n("The address for %1 is not valid.", displayName());
    }
    if (d->profile.needsKey && d->apiKey.isEmpty()) {
        return i18n("The key for %1 is not set.", displayName());
    }
    if (model().isEmpty()) {
        return i18n("The model for %1 is missing.", displayName());
    }
    if (!d->apiKey.isEmpty() && !keyMayTravel(url)) {
        return i18n("The address uses http: the key is not sent unencrypted to another computer. "
                    "Use https.");
    }
    return {};
}

QString CloudProvider::normalizeBaseUrl(const QString &input)
{
    QString value = input.trimmed();
    if (value.isEmpty()) {
        return {};
    }
    // People rarely type the scheme. The default is https; the local computer
    // almost never has a certificate (speaches, Ollama and vLLM serve http),
    // and there the key may go over http.
    if (!value.contains(QStringLiteral("://"))) {
        const bool loopback = LlmClient::isLoopback(QUrl(QStringLiteral("http://") + value));
        value.prepend(loopback ? QStringLiteral("http://") : QStringLiteral("https://"));
    }
    while (value.endsWith(QLatin1Char('/'))) {
        value.chop(1);
    }
    // The servers' documentation shows the base with `/v1`; the full path is
    // built here, so a pasted `/v1` would become `/v1/v1/...`.
    if (value.endsWith(QStringLiteral("/v1"))) {
        value.chop(3);
    }
    while (value.endsWith(QLatin1Char('/'))) {
        value.chop(1);
    }
    return value;
}

bool CloudProvider::keyMayTravel(const QUrl &url)
{
    return url.scheme() == QLatin1String("https")
        || (url.scheme() == QLatin1String("http") && LlmClient::isLoopback(url));
}

QUrl CloudProvider::endpointFor(const TranscriptionProfile &profile, const QString &baseUrl)
{
    if (profile.custom) {
        const QString base = normalizeBaseUrl(baseUrl);
        return base.isEmpty() ? QUrl() : QUrl(base + QStringLiteral("/v1") + profile.path);
    }
    if (profile.baseUrl.isEmpty()) {
        return {};
    }
    return QUrl(profile.baseUrl + profile.path);
}

QUrl CloudProvider::modelsUrl(const TranscriptionProfile &profile, const QString &baseUrl)
{
    if (profile.modelsPath.isEmpty()) {
        return {};
    }
    if (profile.custom) {
        const QString base = normalizeBaseUrl(baseUrl);
        return base.isEmpty() ? QUrl() : QUrl(base + QStringLiteral("/v1") + profile.modelsPath);
    }
    return QUrl(profile.baseUrl + profile.modelsPath);
}

QStringList CloudProvider::sanitizeTerms(const QStringList &terms, int max, int maxChars, int maxWords)
{
    // `<` and `>` (OpenAI), braces, brackets and backslash (ElevenLabs), line
    // breaks (both): any of them makes the whole request come back refused,
    // and the dictation would be lost because of one term.
    static const QRegularExpression refused(QStringLiteral("[<>{}\\[\\]\\\\]"));
    QStringList out;
    for (QString t : terms) {
        t.remove(refused);
        t = t.simplified();
        if (t.isEmpty() || out.contains(t, Qt::CaseInsensitive)) {
            continue;
        }
        if ((maxChars > 0 && t.size() > maxChars)
            || (maxWords > 0 && t.count(QLatin1Char(' ')) + 1 > maxWords)) {
            continue;
        }
        out << t;
        if (max > 0 && out.size() >= max) {
            break;
        }
    }
    return out;
}

void CloudProvider::transcribe(const QString &wavPath, const Options &options)
{
    auto failLater = [this](TranscriptionError kind, const QString &message, const QString &detail = {}) {
        TranscriptionFailure f;
        f.kind = kind;
        f.message = message;
        f.detail = detail;
        QMetaObject::invokeMethod(this, [this, f] { Q_EMIT failed(f); }, Qt::QueuedConnection);
    };

    if (isBusy()) {
        failLater(TranscriptionError::BadRequest, i18n("A transcription is already in progress."));
        return;
    }
    const QString problem = configurationProblem();
    if (!problem.isEmpty()) {
        failLater(TranscriptionError::NotConfigured, problem);
        return;
    }

    auto *file = new QFile(wavPath);
    if (!file->open(QIODevice::ReadOnly)) {
        const QString detail = file->errorString();
        delete file;
        failLater(TranscriptionError::BadRequest, i18n("Could not read the recorded audio."), detail);
        return;
    }
    const qint64 size = file->size();
    if (size > maxUploadBytes()) {
        delete file;
        failLater(TranscriptionError::PayloadTooLarge,
                  i18n("The recording (%1 MB) exceeds the service limit of %2 MB.",
                       QString::number(size / (1024.0 * 1024.0), 'f', 1),
                       QString::number(maxUploadBytes() / (1024 * 1024))));
        return;
    }

    d->audioBytes = size;
    d->sentModel = options.model.isEmpty() ? model() : options.model;
    const Profile p = d->profile.forModel(d->sentModel);
    d->sentDialect = p.dialect;
    d->sentId = p.id;
    d->sentName = p.name;
    const QString language = options.language;
    // The Vocabulary text comes from the provider; the options' `prompt`, when
    // present, is the probe's and has the final word.
    const QString text = options.prompt.isEmpty() ? d->vocabularyText : options.prompt;
    const QStringList terms = p.vocabulary == Profile::Vocabulary::TermList
        ? sanitizeTerms(d->vocabularyTerms, p.vocabularyMax, p.termMaxChars, p.termMaxWords)
        : QStringList();

    QUrl url = endpoint();
    QNetworkAccessManager *nam = d->nam;
    if (LlmClient::isLoopback(url)) {
        if (!d->direct) {
            d->direct = new QNetworkAccessManager(this);
            d->direct->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        }
        nam = d->direct;
    }

    if (p.dialect == Profile::Dialect::Deepgram) {
        // Deepgram: raw audio in the body, the rest in the URL.
        QStringList query{queryItem(QStringLiteral("model"), d->sentModel)};
        for (const auto &[name, value] : p.extra) {
            query << queryItem(name, value);
        }
        if (language.isEmpty()) {
            query << queryItem(QStringLiteral("detect_language"), QStringLiteral("true"));
        } else {
            query << queryItem(p.languageField.isEmpty() ? QStringLiteral("language") : p.languageField, language);
            for (const auto &[name, value] : p.extraWithLanguage) {
                query << queryItem(name, value);
            }
        }
        for (const QString &t : terms) {
            query << queryItem(p.vocabularyField, t);
        }
        url.setQuery(query.join(QLatin1Char('&')), QUrl::StrictMode);
        QNetworkRequest req = requestFor(url, p, d->apiKey);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QByteArray("audio/wav"));
        d->clock.start();
        d->reply = nam->post(req, file);
        file->setParent(d->reply);
    } else {
        auto *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        file->setParent(multiPart); // the multipart now owns the file
        multiPart->append(textPart(p.modelField, d->sentModel));
        // Empty language = automatic detection: the field is omitted, not sent
        // blank. Providers expect ISO-639-1 ("pt"), never "pt-BR".
        if (!language.isEmpty() && !p.languageField.isEmpty()) {
            multiPart->append(textPart(p.languageField, language));
            for (const auto &[name, value] : p.extraWithLanguage) {
                multiPart->append(textPart(name, value));
            }
        }
        if (p.temperature) {
            multiPart->append(textPart(QStringLiteral("temperature"), QString::number(options.temperature, 'f', 1)));
        }
        if (!p.responseFormat.isEmpty()) {
            multiPart->append(textPart(QStringLiteral("response_format"),
                                       options.verbose ? QStringLiteral("verbose_json") : p.responseFormat));
        }
        switch (p.vocabulary) {
        case Profile::Vocabulary::Prompt:
            if (const QString prompt = promptText(text); !prompt.isEmpty()) {
                multiPart->append(textPart(p.vocabularyField, prompt));
            }
            break;
        case Profile::Vocabulary::Hotwords:
            if (!text.isEmpty()) {
                multiPart->append(textPart(p.vocabularyField, text));
            }
            break;
        case Profile::Vocabulary::TermList:
            for (const QString &t : terms) {
                multiPart->append(textPart(p.vocabularyField, t));
            }
            break;
        case Profile::Vocabulary::None:
            break;
        }
        for (const auto &[name, value] : p.extra) {
            multiPart->append(textPart(name, value));
        }
        // Last: xAI refuses a field after the file.
        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant(QStringLiteral("audio/wav")));
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QVariant(QStringLiteral("form-data; name=\"file\"; filename=\"%1\"")
                                        .arg(QFileInfo(wavPath).fileName())));
        filePart.setBodyDevice(file);
        multiPart->append(filePart);

        QNetworkRequest req = requestFor(url, p, d->apiKey);
        d->clock.start();
        d->reply = nam->post(req, multiPart);
        multiPart->setParent(d->reply);
    }

    connect(d->reply, &QNetworkReply::finished, this, &CloudProvider::handleReply);
    d->timeout->start(d->timeoutMs);
    qCDebug(SURR_NET) << "transcription sent" << id() << d->sentModel << size << "bytes";
}

void CloudProvider::cancel()
{
    if (d->reply) {
        d->reply->abort();
    }
}

void CloudProvider::cleanup()
{
    d->timeout->stop();
    if (d->reply) {
        d->reply->deleteLater(); // the body (multipart or file) is a child of the reply
        d->reply = nullptr;
    }
}

void CloudProvider::finishWithFailure(const TranscriptionFailure &failure)
{
    cleanup();
    Q_EMIT failed(failure);
}

void CloudProvider::handleReply()
{
    QNetworkReply *reply = d->reply;
    if (!reply) {
        return;
    }
    d->timeout->stop();

    const auto latency = std::chrono::milliseconds(d->clock.elapsed());
    const QByteArray body = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError netError = reply->error();
    const bool timedOut = reply->property("surrTimedOut").toBool();

    if (netError != QNetworkReply::NoError && status == 0) {
        const auto effective = timedOut ? QNetworkReply::TimeoutError : netError;
        finishWithFailure(ProviderErrors::fromNetworkError(effective, reply->errorString(), d->sentName));
        return;
    }
    if (status < 200 || status >= 300) {
        int retryAfter = 0;
        const QByteArray header = reply->rawHeader("Retry-After");
        if (!header.isEmpty()) {
            retryAfter = header.toInt();
        }
        finishWithFailure(ProviderErrors::fromHttpStatus(status, body, d->sentName, retryAfter));
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        TranscriptionFailure f;
        f.kind = TranscriptionError::MalformedResponse;
        f.message = i18n("The service returned a response that could not be read.");
        f.detail = parseError.errorString();
        f.httpStatus = status;
        finishWithFailure(f);
        return;
    }

    const QJsonObject root = doc.object();
    QJsonValue textValue;
    if (d->sentDialect == Profile::Dialect::Deepgram) {
        // results.channels[0].alternatives[0].transcript
        const QJsonArray channels = root.value(QStringLiteral("results")).toObject()
                                        .value(QStringLiteral("channels")).toArray();
        const QJsonArray alternatives = channels.isEmpty()
            ? QJsonArray()
            : channels.first().toObject().value(QStringLiteral("alternatives")).toArray();
        if (!alternatives.isEmpty()) {
            textValue = alternatives.first().toObject().value(QStringLiteral("transcript"));
        }
    } else {
        textValue = root.value(QStringLiteral("text"));
    }
    if (!textValue.isString()) {
        TranscriptionFailure f;
        f.kind = TranscriptionError::MalformedResponse;
        f.message = i18n("The service responded without the transcribed text.");
        f.httpStatus = status;
        finishWithFailure(f);
        return;
    }
    const QString text = textValue.toString().trimmed();
    if (text.isEmpty()) {
        TranscriptionFailure f;
        f.kind = TranscriptionError::EmptyResult;
        f.message = i18n("Nothing was recognized in the audio.");
        f.httpStatus = status;
        finishWithFailure(f);
        return;
    }

    TranscriptionResult result;
    result.text = text;
    result.provider = d->sentId;
    result.model = d->sentModel;
    result.latency = latency;
    result.audioBytes = d->audioBytes;

    cleanup();
    // Never log the transcribed text: it is the user's speech.
    qCDebug(SURR_NET) << "transcription finished" << d->sentId << latency.count() << "ms" << text.size() << "characters";
    Q_EMIT finished(result);
}

void CloudProvider::listModels(const TranscriptionProfile &profile, const QString &baseUrl, const QString &apiKey,
                               QNetworkAccessManager *nam, QObject *context,
                               std::function<void(const QStringList &, const QString &)> done)
{
    const QUrl url = modelsUrl(profile, baseUrl);
    if (!url.isValid() || url.host().isEmpty()) {
        done({}, profile.modelsPath.isEmpty() ? i18n("this provider does not publish a list")
                                              : i18n("the address is missing"));
        return;
    }
    if (!apiKey.isEmpty() && !keyMayTravel(url)) {
        done({}, i18n("address without https: the key is not sent"));
        return;
    }
    QNetworkRequest req = requestFor(url, profile, apiKey);
    req.setTransferTimeout(kListTimeoutMs);
    QNetworkAccessManager *use = nam;
    QPointer<QNetworkAccessManager> direct;
    if (LlmClient::isLoopback(url)) {
        direct = new QNetworkAccessManager(context);
        direct->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        use = direct;
    }
    QNetworkReply *reply = use->get(req);
    const QString filter = profile.modelsFilter;
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, direct, filter, done] {
        reply->deleteLater();
        if (direct) {
            direct->deleteLater();
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status < 200 || status >= 300) {
            done({}, status == 401 || status == 403 ? i18n("the key was refused")
                     : status != 0                  ? QStringLiteral("HTTP %1").arg(status)
                                                    : reply->errorString());
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonArray items = doc.isArray() ? doc.array() : doc.object().value(QStringLiteral("data")).toArray();
        const QRegularExpression keep(filter, QRegularExpression::CaseInsensitiveOption);
        QStringList models;
        for (const QJsonValue &v : items) {
            const QString id = v.isString() ? v.toString() : v.toObject().value(QStringLiteral("id")).toString();
            if (!id.isEmpty() && !models.contains(id) && (filter.isEmpty() || keep.match(id).hasMatch())) {
                models << id;
            }
        }
        models.sort();
        done(models, {});
    });
}

} // namespace surr
