#pragma once

#include "ReleaseManifest.h"

#include <QObject>
#include <QStringList>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;

namespace surr {

/// Where the versions come from and how to verify them.
struct UpdateSource {
    QUrl releasesUrl;           ///< …/surr/releases
    QStringList allowedHosts;   ///< also apply on every redirect
    QString keyring;            ///< keyring with the releases' public key
    QStringList trustedFingerprints;
    QString gpgv = QStringLiteral("/usr/bin/gpgv");
    int timeoutMs = 30'000;
    /// Only the test package, which points to a server on 127.0.0.1, uses http.
    bool allowLoopbackHttp = false;

    /// The source for this build (SURR_UPDATE_* from surr_config.h): the
    /// installed keyring or, in the development build, the one in the source tree.
    static UpdateSource builtin();
    QUrl latestManifestUrl() const;
    QUrl manifestUrl(const QString &appVersion) const;
    QUrl packageUrl(const ReleaseManifest &manifest) const;
    /// The release page, for "See what's new".
    QUrl releasePage(const QString &appVersion) const;
};

/// A manifest whose signature checked out, with the exact bytes that were
/// signed: those are what goes to the root helper, which verifies again.
struct VerifiedRelease {
    ReleaseManifest manifest;
    QByteArray manifestBytes;
    QByteArray signatureBytes;
};

struct UpdateCheck {
    enum class Outcome { UpToDate, Available, Failed };
    Outcome outcome = Outcome::Failed;
    QString latestVersion;   ///< the application version the release announces
    VerifiedRelease release; ///< in Available: verified by the signature
    QString code;            ///< in Failed: stable (log, D-Bus)
    QString message;         ///< in Failed: a sentence for the screen
};

/**
 * Asks the release which version is the newest and verifies the signature
 * before believing it.
 *
 * The network rules are those of `ModelDownloader`: https only and allowed
 * hosts only, including on every redirect (GitHub's `latest/download/…` goes
 * through two), a small response with a timeout, and the application proxy.
 * The signature goes through `gpgv` (the same one APT uses), with the
 * package's keyring and the fingerprints fixed in the binary.
 */
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~UpdateChecker() override;

    void setSource(const UpdateSource &source);
    const UpdateSource &source() const;

    using Done = std::function<void(const UpdateCheck &)>;

    /**
     * Is there a version newer than @p installedVersion? A Debian version
     * ("0.9.0-1", from the installed package) is compared with the release's
     * package version; an application version ("0.9.0", compiled) is compared
     * with the application's.
     *
     * With no greater version, it is a single request. The signature is only
     * downloaded to verify a new version, before any notice.
     */
    void check(const QString &installedVersion, Done done);
    /// The signed manifest of a published version: the one for rolling back.
    void fetchRelease(const QString &appVersion, Done done);
    /// Abandons whatever is in progress; the callback is not called.
    void cancel();

private:
    /// Runs gpgv; @p done receives empty (valid), the reason for the refusal, or
    /// "gpgv: …" when gpgv itself did not run.
    void verify(const QByteArray &manifest, const QByteArray &signature, std::function<void(const QString &)> done);

    struct Private;
    Private *d;
};

} // namespace surr
