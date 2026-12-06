#include "UpdateManager.h"

#include "Settings.h"
#include "SurrDebug.h"
#include "TrayIcon.h"
#include "UpdateChecker.h"
#include "UpdateDownloader.h"
#include "UpdatePolicy.h"
#include "HistoryStore.h"
#include "surr_config.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QTimer>

#include <cerrno>
#include <csignal>

#include <sys/types.h>

namespace surr {

namespace {
/// When the check is turned back on in the Settings, the first one comes soon.
constexpr int kAfterEnableMs = 10'000;
/// Download progress on D-Bus: at most one notice every 250 ms.
constexpr qint64 kProgressEveryMs = 250;
// How often the daemon checks whether the supervisor is still alive.
constexpr int kSupervisorWatchMs = 1000;
} // namespace

struct UpdateManager::Private {
    Settings *settings = nullptr;
    TrayIcon *tray = nullptr;
    UpdateChecker *checker = nullptr;
    UpdateDownloader *downloader = nullptr;
    QTimer *timer = nullptr;
    bool automatic = true;
    bool started = false;
    bool checking = false;
    int failures = 0;

    // How this surr was installed (found out once, at startup).
    bool probed = false;
    bool packaged = false;
    QString package; ///< installed Debian version
    QString reason;  ///< why it cannot install itself

    QString state = QStringLiteral("idle");
    QString available;
    VerifiedRelease release;
    QString code;
    QString message;
    QDateTime checkedAt;
    qint64 received = 0;
    qint64 total = 0;
    qint64 lastProgressMs = 0;

    // The supervisor this daemon started (0: none) and the timer watching it.
    qint64 supervisorPid = 0;
    QTimer *supervisorWatch = nullptr;
    QString supervisorProgram; ///< empty: this very binary (the test swaps it)
};

UpdateManager::UpdateManager(Settings *settings, TrayIcon *tray, QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , d(new Private)
{
    d->settings = settings;
    d->tray = tray;
    d->checker = new UpdateChecker(nam, this);
    d->downloader = new UpdateDownloader(nam, this);
    d->timer = new QTimer(this);
    d->timer->setSingleShot(true);
    connect(d->timer, &QTimer::timeout, this, [this] { runCheck(false); });

    connect(d->downloader, &UpdateDownloader::progress, this, [this](qint64 received, qint64 total) {
        d->received = received;
        d->total = total;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - d->lastProgressMs >= kProgressEveryMs || received == total) {
            d->lastProgressMs = now;
            Q_EMIT statusChanged(statusJson());
        }
    });
    connect(d->downloader, &UpdateDownloader::failed, this, [this](const QString &code, const QString &message) {
        d->code = code;
        d->message = message;
        setState(QStringLiteral("failed"));
        // The user asked for it: the failure becomes a notice, and the current version carries on.
        d->tray->notify(QStringLiteral("Surr"), i18n("%1 Surr stays on the current version.", message), true);
        scheduleNext();
    });
    d->supervisorWatch = new QTimer(this);
    d->supervisorWatch->setInterval(kSupervisorWatchMs);
    connect(d->supervisorWatch, &QTimer::timeout, this, [this] {
        if (d->supervisorPid > 0 && !(::kill(pid_t(d->supervisorPid), 0) != 0 && errno == ESRCH)) {
            return; // still driving
        }
        // The supervisor finished and this daemon is still up: the swap did
        // not happen (password canceled, helper refused, update postponed),
        // and the notice about it is the supervisor's. The version is offered
        // again and the schedule restarts. Without this, the state stayed at
        // "installing" until the next login, with Update and "Check now"
        // dead (found in the 0.9 human test, 2026-12-03).
        d->supervisorWatch->stop();
        d->supervisorPid = 0;
        qCInfo(SURR_APP) << "the supervisor finished and the version did not change; the update is offered again";
        setState(d->available.isEmpty() ? QStringLiteral("idle") : QStringLiteral("available"));
        scheduleNext();
    });

    connect(d->downloader, &UpdateDownloader::prepared, this, [this](const QString &dir) {
        // The supervisor is born from the binary that is on disk right now,
        // this version's: it is the one that drives the swap and the
        // rollback, even if the new version does not come up. From here on
        // this daemon only exits, when it asks.
        const QStringList args{QStringLiteral("--update-apply"), dir, QStringLiteral("--from"), d->package,
                               QStringLiteral("--to"), d->release.manifest.packageVersion};
        const QString program =
            d->supervisorProgram.isEmpty() ? QCoreApplication::applicationFilePath() : d->supervisorProgram;
        qint64 pid = 0;
        if (!QProcess::startDetached(program, args, QString(), &pid)) {
            d->code = QStringLiteral("supervisor");
            d->message = i18n("Could not start the installation.");
            setState(QStringLiteral("failed"));
            d->tray->notify(QStringLiteral("Surr"), d->message, true);
            return;
        }
        qCInfo(SURR_APP) << "update handed to the supervisor:" << d->package << "→"
                         << d->release.manifest.packageVersion;
        d->supervisorPid = pid;
        d->supervisorWatch->start();
        setState(QStringLiteral("installing"));
    });
}

UpdateManager::~UpdateManager() { delete d; }

void UpdateManager::start()
{
    d->started = true;
    d->automatic = d->settings->updateCheckAutomatically();
    // Downloads of old attempts (with the history copy, which holds dictated
    // text) are removed; except when a swap is in progress (the marker exists).
    if (!QFileInfo::exists(pendingMarkerPath())) {
        const QDir root(cacheRoot());
        for (const QString &entry : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            QDir(root.filePath(entry)).removeRecursively();
        }
    }
    probe();
}

QString UpdateManager::pendingMarkerPath()
{
    return HistoryStore::defaultDirectory() + QStringLiteral("/atualizacao-pendente.json");
}

QString UpdateManager::cacheRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/surr/atualizacao");
}

bool UpdateManager::restoreHistorySnapshot(const QString &snapshotDir)
{
    const QString live = HistoryStore::defaultDirectory();
    const QString db = HistoryStore::databaseFileName();
    bool ok = true;
    for (const QString &name : QStringList{db, db + QStringLiteral("-wal"), db + QStringLiteral("-shm")}) {
        QFile::remove(live + QLatin1Char('/') + name);
        const QString saved = snapshotDir + QLatin1Char('/') + name;
        if (QFileInfo::exists(saved)) {
            ok = QFile::copy(saved, live + QLatin1Char('/') + name) && ok;
        }
    }
    return ok;
}

QString UpdateManager::resolvePendingUpdate()
{
    QFile file(pendingMarkerPath());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonObject marker = QJsonDocument::fromJson(file.read(16 * 1024)).object();
    file.close();
    const qint64 supervisor = marker.value(QLatin1String("supervisorPid")).toInteger();
    if (supervisor > 0 && ::kill(pid_t(supervisor), 0) == 0) {
        return {}; // the supervisor is still taking care of this swap
    }
    const QString from = ReleaseFormat::upstreamVersion(marker.value(QLatin1String("from")).toString());
    const QString to = ReleaseFormat::upstreamVersion(marker.value(QLatin1String("to")).toString());
    const QString snapshot = marker.value(QLatin1String("snapshot")).toString();
    // Only what belongs to the update is deleted: the marker is the user's
    // and could point anywhere.
    const QString transaction = QFileInfo(snapshot).path();
    const bool ours = !snapshot.isEmpty() && QFileInfo(transaction).path() == cacheRoot();

    QString message;
    if (from == QLatin1String(SURR_VERSION_STRING)) {
        // The rollback happened without the supervisor finishing (the boot
        // unit, or it died): if the new version migrated the history, the
        // copy comes back, or this version would open it read-only.
        const QString db = HistoryStore::defaultDirectory() + QLatin1Char('/') + HistoryStore::databaseFileName();
        if (ours && HistoryStore::schemaVersionAt(db) > HistoryStore::kSchemaVersion) {
            const bool restored = restoreHistorySnapshot(snapshot);
            qCInfo(SURR_APP) << "update interrupted: history restored to the pre-swap copy:" << restored;
        }
        message = i18n("The update to version %1 was interrupted and undone. Surr stays on version %2.", to, from);
    } else if (to == QLatin1String(SURR_VERSION_STRING)) {
        message = i18n("Surr updated to version %1.", to);
    }
    qCInfo(SURR_APP) << "update marker resolved:" << from << "→" << to << "on version" << SURR_VERSION_STRING;
    QFile::remove(pendingMarkerPath());
    if (ours) {
        QDir(transaction).removeRecursively();
    }
    return message;
}

void UpdateManager::probe()
{
    // Only the packaged surr installs itself: the binary in /usr/bin, the
    // helper's pieces in place and dpkg reporting the same version as this
    // binary.
    const QString exe = QCoreApplication::applicationFilePath();
    auto finish = [this] {
        d->probed = true;
        qCInfo(SURR_APP) << "update:" << (d->packaged ? QStringLiteral("package ") + d->package : d->reason);
        Q_EMIT statusChanged(statusJson());
        if (d->automatic) {
            d->timer->start(int(UpdatePolicy::kFirstCheckDelayMs));
        }
    };
    if (exe != QLatin1String(SURR_UPDATE_PACKAGED_BINARY)) {
        d->reason = i18n("This Surr did not come from the .deb package; update it the same way you installed it.");
        finish();
        return;
    }
    if (!QFileInfo::exists(QStringLiteral(SURR_UPDATE_HELPER_INSTALLED))
        || !QFileInfo::exists(QStringLiteral(SURR_UPDATE_POLKIT_POLICY_INSTALLED))
        || !QFileInfo::exists(QStringLiteral("/usr/bin/pkexec"))) {
        d->reason = i18n("Package parts needed for self-installation are missing (the helper, polkit or pkexec).");
        finish();
        return;
    }
    auto *query = new QProcess(this);
    connect(query, &QProcess::finished, this, [this, query, finish](int exitCode, QProcess::ExitStatus status) {
        query->deleteLater();
        const QStringList parts = QString::fromUtf8(query->readAllStandardOutput()).trimmed().split(QLatin1Char('|'));
        const QString dpkgStatus = parts.value(0).trimmed();
        const QString version = parts.value(1).trimmed();
        if (status == QProcess::NormalExit && exitCode == 0 && dpkgStatus == QLatin1String("ii")
            && ReleaseFormat::upstreamVersion(version) == QLatin1String(SURR_VERSION_STRING)) {
            d->packaged = true;
            d->package = version;
        } else {
            d->reason = i18n("dpkg does not confirm this Surr as the installed package.");
        }
        finish();
    });
    connect(query, &QProcess::errorOccurred, this, [this, query, finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            query->deleteLater();
            d->reason = i18n("Without dpkg-query, the package cannot be checked.");
            finish();
        }
    });
    query->start(QStringLiteral("dpkg-query"), {QStringLiteral("-W"), QStringLiteral("-f=${db:Status-Abbrev}|${Version}"),
                                                QStringLiteral("surr")});
}

void UpdateManager::startForTest(const UpdateSource &source, const QString &package, const QString &supervisor)
{
    d->supervisorProgram = supervisor;
    d->checker->setSource(source);
    d->downloader->setSource(source);
    d->started = true;
    d->automatic = false;
    d->probed = true;
    d->packaged = true;
    d->package = package;
}

QString UpdateManager::installedVersion() const
{
    // Package: the Debian version (the revision counts). Built from source: the application's.
    return d->packaged ? d->package : QStringLiteral(SURR_VERSION_STRING);
}

void UpdateManager::setAutomatic(bool enabled)
{
    if (enabled == d->automatic) {
        return;
    }
    d->automatic = enabled;
    if (!enabled) {
        d->timer->stop();
        d->tray->setUpdateAvailable(QString());
    } else if (d->probed) {
        d->timer->start(kAfterEnableMs);
    }
    qCInfo(SURR_APP) << "automatic update check" << (enabled ? "on" : "off");
    Q_EMIT statusChanged(statusJson());
}

void UpdateManager::checkNow()
{
    if (!d->probed) {
        return; // startup is still discovering the installation
    }
    d->timer->stop();
    runCheck(true);
}

void UpdateManager::runCheck(bool manual)
{
    if (d->checking || d->state == QLatin1String("preparing") || d->state == QLatin1String("installing")) {
        return;
    }
    if (!manual && !d->automatic) {
        return;
    }
    d->checking = true;
    if (manual || d->available.isEmpty()) {
        setState(QStringLiteral("checking"));
    }
    d->checker->check(installedVersion(), [this, manual](const UpdateCheck &r) {
        d->checking = false;
        d->checkedAt = QDateTime::currentDateTimeUtc();
        switch (r.outcome) {
        case UpdateCheck::Outcome::UpToDate:
            d->failures = 0;
            d->available.clear();
            d->release = {};
            d->code.clear();
            d->message.clear();
            d->tray->setUpdateAvailable(QString());
            setState(QStringLiteral("up-to-date"));
            break;
        case UpdateCheck::Outcome::Available: {
            d->failures = 0;
            d->available = r.latestVersion;
            d->release = r.release;
            d->code.clear();
            d->message.clear();
            const bool skipped = d->settings->updateSkippedVersion() == d->available;
            d->tray->setUpdateAvailable(skipped || !d->automatic ? QString() : d->available);
            // "Check now" shows on the page itself; the notice belongs to the automatic check.
            const QDateTime now = QDateTime::currentDateTimeUtc();
            if (!manual && d->automatic
                && UpdatePolicy::shouldNotify(d->available, d->settings->updateSkippedVersion(),
                                              d->settings->updateNotifiedVersion(), d->settings->updateNotifiedAt(), now)) {
                d->tray->notifyUpdateAvailable(d->available, QStringLiteral(SURR_VERSION_STRING), d->packaged);
                d->settings->setUpdateNotifiedVersion(d->available);
                d->settings->setUpdateNotifiedAt(now);
                d->settings->save();
            }
            qCInfo(SURR_APP) << "new version available:" << d->available;
            setState(QStringLiteral("available"));
            break;
        }
        case UpdateCheck::Outcome::Failed:
            ++d->failures;
            d->code = r.code;
            d->message = r.message;
            qCInfo(SURR_APP) << "update check failed:" << r.code;
            // A transient failure does not erase the new version already found.
            setState(d->available.isEmpty() ? QStringLiteral("failed") : QStringLiteral("available"));
            break;
        }
        scheduleNext();
    });
}

void UpdateManager::scheduleNext()
{
    if (!d->automatic) {
        return;
    }
    const double jitter = QRandomGenerator::global()->generateDouble() * 2.0 - 1.0;
    d->timer->start(int(UpdatePolicy::nextCheckDelayMs(d->failures, jitter)));
}

void UpdateManager::install()
{
    if (d->state != QLatin1String("available") && d->state != QLatin1String("failed")) {
        return;
    }
    if (d->available.isEmpty() || !d->packaged) {
        return;
    }
    d->timer->stop();
    // A background check in progress loses its turn: the check below replaces
    // it, and its reply never arrives. Without clearing the flag, runCheck
    // would think one is still in progress and the schedule would stop for
    // good.
    d->checking = false;
    d->code.clear();
    d->message.clear();
    d->received = 0;
    d->total = 0;
    setState(QStringLiteral("preparing"));
    // Checks again before downloading: between the last check (hourly) and the
    // click a newer version may have come out, and Update always installs the
    // newest one published at that moment (Daniel's choice in the 0.9 human
    // test, 2026-12-03).
    d->checker->check(installedVersion(), [this](const UpdateCheck &r) {
        d->checkedAt = QDateTime::currentDateTimeUtc();
        switch (r.outcome) {
        case UpdateCheck::Outcome::Available:
            if (r.latestVersion != d->available) {
                qCInfo(SURR_APP) << "at click time, the newest is" << r.latestVersion << "(was" << d->available
                                 << ")";
            }
            d->available = r.latestVersion;
            d->release = r.release;
            d->tray->setUpdateAvailable(d->available);
            break;
        case UpdateCheck::Outcome::UpToDate:
            // The announced version was taken down: nothing to install.
            qCInfo(SURR_APP) << "at click time, no newer version published";
            d->tray->notify(QStringLiteral("Surr"),
                            i18n("Version %1 is no longer published. Surr stays on the current version.",
                                 d->available));
            d->available.clear();
            d->release = {};
            d->tray->setUpdateAvailable(QString());
            setState(QStringLiteral("up-to-date"));
            scheduleNext();
            return;
        case UpdateCheck::Outcome::Failed:
            // Without the confirmation from now, the version already checked
            // stands (signed, with the SHA-256 pinned in the manifest); if the
            // network is down, the download will say so.
            qCInfo(SURR_APP) << "at click time, the check failed:" << r.code << "; carrying on with"
                             << d->available;
            break;
        }
        const QString dir = cacheRoot() + QLatin1Char('/') + d->release.manifest.version;
        qCInfo(SURR_APP) << "preparing the update to" << d->release.manifest.packageVersion;
        d->downloader->prepare(d->release, d->package, dir);
    });
}

void UpdateManager::skip()
{
    if (d->available.isEmpty()) {
        return;
    }
    d->settings->setUpdateSkippedVersion(d->available);
    d->settings->save();
    d->tray->setUpdateAvailable(QString());
    Q_EMIT statusChanged(statusJson());
}

void UpdateManager::openNotes()
{
    if (!d->available.isEmpty()) {
        QDesktopServices::openUrl(d->checker->source().releasePage(d->available));
    }
}

void UpdateManager::setState(const QString &state)
{
    d->state = state;
    Q_EMIT statusChanged(statusJson());
}

QString UpdateManager::statusJson() const
{
    const bool canInstall = d->packaged && !d->available.isEmpty();
    QJsonObject o{
        {QStringLiteral("state"), d->state},
        {QStringLiteral("enabled"), d->automatic},
        {QStringLiteral("installed"), QStringLiteral(SURR_VERSION_STRING)},
        {QStringLiteral("package"), d->package},
        {QStringLiteral("packaged"), d->packaged},
        {QStringLiteral("canInstall"), canInstall},
        {QStringLiteral("reason"), d->reason},
        {QStringLiteral("available"), d->available},
        {QStringLiteral("notesUrl"),
         d->available.isEmpty() ? QString() : d->checker->source().releasePage(d->available).toString()},
        {QStringLiteral("skipped"), d->settings->updateSkippedVersion()},
        {QStringLiteral("checkedAt"), d->checkedAt.isValid() ? d->checkedAt.toString(Qt::ISODate) : QString()},
        {QStringLiteral("code"), d->code},
        {QStringLiteral("message"), d->message},
        {QStringLiteral("received"), double(d->received)},
        {QStringLiteral("total"), double(d->total)},
    };
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

} // namespace surr
