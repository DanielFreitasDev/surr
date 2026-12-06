#pragma once

#include "LlmClient.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace surr {

/// Everything the refinement of a dictation needs, already resolved from the
/// surrrc and from KWallet by the caller.
struct PostProcessConfig {
    QString providerId;
    QString baseUrl;
    QString model;
    QString apiKey;
    QString promptName;
    QString promptText;
    QStringList terms;     ///< fixed spelling (Vocabulary + custom words)
    QString replacements;  ///< the Replacements, shown to the LLM as errors already seen
    int timeoutSeconds = 30;
    double minLengthRatio = 0.3;
    double maxLengthRatio = 3.0;
};

struct PostProcessOutcome {
    bool ok = false;
    QString text;          ///< the refined text, when ok
    QString failure;       ///< code, when not ok (never with text)
    qint64 latencyMs = 0;
    QString model;         ///< the model actually requested
};

/**
 * The post-processing of a text (F8.6): asks the LLM and checks the response.
 *
 * **Failure, timeout, an empty response or one of absurd length deliver
 * nothing**: the result comes with `ok = false`, and the caller delivers the
 * original text, with a notice. Refinement never makes a dictation get lost.
 */
class PostProcessor : public QObject
{
    Q_OBJECT
public:
    explicit PostProcessor(QNetworkAccessManager *nam, QObject *parent = nullptr);

    void run(const PostProcessConfig &config, const QString &text,
             std::function<void(const PostProcessOutcome &)> done);
    void cancel();
    LlmClient *client() const { return m_client; }

    /// Where a failed refinement happened: a dictation (the raw text was
    /// pasted) or a refinement asked from the history (nothing changed).
    enum class NoticeContext { Dictation, History };

    /// The short notice for the capsule or the history page, from the
    /// failure code.
    static QString noticeFor(const QString &failure, NoticeContext context = NoticeContext::Dictation);

private:
    LlmClient *m_client;
};

} // namespace surr
