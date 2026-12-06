#pragma once

#include "ITranscriptionProvider.h"
#include "TranscriptionProfiles.h"

#include <QStringList>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;

namespace surr {

/**
 * Transcription through a cloud provider from the catalog (`TranscriptionProfiles`).
 *
 * One class serves them all: the profile says the dialect, the address, where
 * the key goes and the name of each field. Rules that hold for every provider:
 *
 *  - **The key only travels encrypted.** With a key, `http://` is allowed only
 *    for the local computer (the `LlmClient` rule). Redirects only within the
 *    same origin, so the key header does not follow to another host.
 *  - **The file goes last** in the form: xAI requires it, the others do not
 *    care.
 *  - **Nothing from the dictation goes to the log**, nor the key: only sizes
 *    and times.
 *  - **The local computer goes without a proxy:** the application proxy does
 *    not reach loopback.
 *
 * One transcription at a time, as `ITranscriptionProvider` requires.
 * Reconfiguring (profile, key, model) applies to the next request, never to
 * the one in progress: the daemon reconfigures the same object on every
 * reload.
 */
class CloudProvider : public ITranscriptionProvider
{
    Q_OBJECT
public:
    CloudProvider(const TranscriptionProfile &profile, QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~CloudProvider() override;

    void setProfile(const TranscriptionProfile &profile);
    const TranscriptionProfile &profile() const;

    void setApiKey(const QString &key);
    bool hasApiKey() const;
    /// Address typed by the user, for custom providers. Accepts whatever gets
    /// typed: no scheme, with or without `/v1`, with a trailing slash.
    void setBaseUrl(const QString &baseUrl);
    QString baseUrl() const;
    /// Overrides the full request address (tests).
    void setEndpoint(const QUrl &url);
    QUrl endpoint() const;
    /// Chosen model; empty = the profile default.
    void setModel(const QString &model);
    QString model() const;
    /**
     * The Vocabulary. @p text goes whole where the provider expects text
     * (`prompt`, `hotwords`); @p terms, one by one, where it expects a list
     * (`keyterm`, `keywords[]`, `context_bias`...).
     */
    void setVocabulary(const QString &text, const QStringList &terms);
    /// Maximum total request time. Default 90 s.
    void setTimeoutMs(int ms);

    QString id() const override;
    QString displayName() const override;
    bool isConfigured() const override;
    qint64 maxUploadBytes() const override;
    bool isBusy() const override;
    void transcribe(const QString &wavPath, const Options &options) override;
    void cancel() override;

    /// What is missing to transcribe, as a sentence for the screen; empty if nothing.
    QString configurationProblem() const;

    static QString normalizeBaseUrl(const QString &input);
    /// May the key go to @p url? Always over https; over http, only to the
    /// local computer.
    static bool keyMayTravel(const QUrl &url);
    /// The request address of @p profile with the typed address @p baseUrl.
    static QUrl endpointFor(const TranscriptionProfile &profile, const QString &baseUrl);
    /// The model list address; invalid if the provider has no list.
    static QUrl modelsUrl(const TranscriptionProfile &profile, const QString &baseUrl);
    /**
     * Lists the provider's transcription models, filtered by the profile and
     * sorted. @p done is called exactly once: with the list, or with the error
     * as a short phrase.
     */
    static void listModels(const TranscriptionProfile &profile, const QString &baseUrl, const QString &apiKey,
                           QNetworkAccessManager *nam, QObject *context,
                           std::function<void(const QStringList &, const QString &)> done);
    /// The terms as the provider accepts them: no line breaks or the
    /// characters that OpenAI and ElevenLabs refuse, within the size and count
    /// limits, without repeats. A term that is too long is left out instead of
    /// cut: cut in half, it would teach the wrong spelling.
    static QStringList sanitizeTerms(const QStringList &terms, int max, int maxChars = 0, int maxWords = 0);

private:
    void handleReply();
    void finishWithFailure(const TranscriptionFailure &failure);
    void cleanup();

    struct Private;
    Private *d;
};

} // namespace surr
