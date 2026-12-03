#include "UpdateManager.h"

#include "Settings.h"
#include "SurrDebug.h"
#include "TrayIcon.h"
#include "UpdateChecker.h"
#include "UpdateDownloader.h"
#include "UpdatePolicy.h"
#include "HistoryStore.h"
#include "surr_config.h"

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
/// Ao religar a verificação nas Configurações, a primeira vem logo.
constexpr int kAfterEnableMs = 10'000;
/// Progresso do download no D-Bus: no máximo um aviso a cada 250 ms.
constexpr qint64 kProgressEveryMs = 250;
// De quanto em quanto o daemon olha se o supervisor ainda está vivo.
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

    // Como este surr foi instalado (descoberto uma vez, na partida).
    bool probed = false;
    bool packaged = false;
    QString package; ///< versão Debian instalada
    QString reason;  ///< por que não se instala sozinho

    QString state = QStringLiteral("idle");
    QString available;
    VerifiedRelease release;
    QString code;
    QString message;
    QDateTime checkedAt;
    qint64 received = 0;
    qint64 total = 0;
    qint64 lastProgressMs = 0;

    // O supervisor que este daemon subiu (0: nenhum) e quem o vigia.
    qint64 supervisorPid = 0;
    QTimer *supervisorWatch = nullptr;
    QString supervisorProgram; ///< vazio: este mesmo binário (o teste troca)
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
        // Foi pedido pela pessoa: a falha vira aviso, e a versão atual segue.
        d->tray->notify(QStringLiteral("Surr"), message + QStringLiteral(" O Surr continua na versão atual."), true);
        scheduleNext();
    });
    d->supervisorWatch = new QTimer(this);
    d->supervisorWatch->setInterval(kSupervisorWatchMs);
    connect(d->supervisorWatch, &QTimer::timeout, this, [this] {
        if (d->supervisorPid > 0 && !(::kill(pid_t(d->supervisorPid), 0) != 0 && errno == ESRCH)) {
            return; // ainda conduzindo
        }
        // O supervisor terminou e este daemon continua de pé: a troca não
        // aconteceu (senha cancelada, ajudante recusou, atualização adiada), e
        // o aviso disso é dele. A versão volta a ser oferecida e o horário
        // recomeça. Sem isso, o estado ficava em "installing" até o próximo
        // login, com o Atualizar e o "Procurar agora" mudos (achado na prova
        // humana da 0.9, 2026-12-03).
        d->supervisorWatch->stop();
        d->supervisorPid = 0;
        qCInfo(SURR_APP) << "o supervisor terminou e a versão não mudou; a atualização volta a ser oferecida";
        setState(d->available.isEmpty() ? QStringLiteral("idle") : QStringLiteral("available"));
        scheduleNext();
    });

    connect(d->downloader, &UpdateDownloader::prepared, this, [this](const QString &dir) {
        // O supervisor nasce do binário que está no disco agora, o desta
        // versão: é ele que conduz a troca e a volta, mesmo que a versão nova
        // não suba. Daqui em diante este daemon só sai, quando ele pedir.
        const QStringList args{QStringLiteral("--update-apply"), dir, QStringLiteral("--from"), d->package,
                               QStringLiteral("--to"), d->release.manifest.packageVersion};
        const QString program =
            d->supervisorProgram.isEmpty() ? QCoreApplication::applicationFilePath() : d->supervisorProgram;
        qint64 pid = 0;
        if (!QProcess::startDetached(program, args, QString(), &pid)) {
            d->code = QStringLiteral("supervisor");
            d->message = QStringLiteral("Não foi possível iniciar a instalação.");
            setState(QStringLiteral("failed"));
            d->tray->notify(QStringLiteral("Surr"), d->message, true);
            return;
        }
        qCInfo(SURR_APP) << "atualização entregue ao supervisor:" << d->package << "→"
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
    // Downloads de tentativas antigas (com a cópia do histórico, que tem texto
    // ditado) saem; só não quando uma troca está em andamento (a marca existe).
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
        return {}; // o supervisor ainda está cuidando desta troca
    }
    const QString from = ReleaseFormat::upstreamVersion(marker.value(QLatin1String("from")).toString());
    const QString to = ReleaseFormat::upstreamVersion(marker.value(QLatin1String("to")).toString());
    const QString snapshot = marker.value(QLatin1String("snapshot")).toString();
    // Só se apaga o que é da atualização: a marca é do usuário e poderia
    // apontar para qualquer lugar.
    const QString transaction = QFileInfo(snapshot).path();
    const bool ours = !snapshot.isEmpty() && QFileInfo(transaction).path() == cacheRoot();

    QString message;
    if (from == QLatin1String(SURR_VERSION_STRING)) {
        // A volta aconteceu sem o supervisor terminar (a unidade de boot, ou ele
        // morreu): se a versão nova migrou o histórico, a cópia volta, ou esta
        // versão o abriria só para leitura.
        const QString db = HistoryStore::defaultDirectory() + QLatin1Char('/') + HistoryStore::databaseFileName();
        if (ours && HistoryStore::schemaVersionAt(db) > HistoryStore::kSchemaVersion) {
            const bool restored = restoreHistorySnapshot(snapshot);
            qCInfo(SURR_APP) << "atualização interrompida: histórico devolvido à cópia de antes da troca:" << restored;
        }
        message = QStringLiteral("A atualização para a versão %1 foi interrompida e desfeita. O Surr continua na versão %2.")
                      .arg(to, from);
    } else if (to == QLatin1String(SURR_VERSION_STRING)) {
        message = QStringLiteral("Surr atualizado para a versão %1.").arg(to);
    }
    qCInfo(SURR_APP) << "marca de atualização resolvida:" << from << "→" << to << "na versão" << SURR_VERSION_STRING;
    QFile::remove(pendingMarkerPath());
    if (ours) {
        QDir(transaction).removeRecursively();
    }
    return message;
}

void UpdateManager::probe()
{
    // Só o surr do pacote se instala sozinho: o binário em /usr/bin, as peças
    // do ajudante no lugar e o dpkg dizendo a mesma versão deste binário.
    const QString exe = QCoreApplication::applicationFilePath();
    auto finish = [this] {
        d->probed = true;
        qCInfo(SURR_APP) << "atualização:" << (d->packaged ? QStringLiteral("pacote ") + d->package : d->reason);
        Q_EMIT statusChanged(statusJson());
        if (d->automatic) {
            d->timer->start(int(UpdatePolicy::kFirstCheckDelayMs));
        }
    };
    if (exe != QLatin1String(SURR_UPDATE_PACKAGED_BINARY)) {
        d->reason = QStringLiteral("Este Surr não veio do pacote .deb; atualize pelo mesmo caminho em que instalou.");
        finish();
        return;
    }
    if (!QFileInfo::exists(QStringLiteral(SURR_UPDATE_HELPER_INSTALLED))
        || !QFileInfo::exists(QStringLiteral(SURR_UPDATE_POLKIT_POLICY_INSTALLED))
        || !QFileInfo::exists(QStringLiteral("/usr/bin/pkexec"))) {
        d->reason = QStringLiteral("Faltam peças do pacote para instalar sozinho (o ajudante, o polkit ou o pkexec).");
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
            d->reason = QStringLiteral("O dpkg não confirma este Surr como o pacote instalado.");
        }
        finish();
    });
    connect(query, &QProcess::errorOccurred, this, [this, query, finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            query->deleteLater();
            d->reason = QStringLiteral("Sem dpkg-query, não dá para conferir o pacote.");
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
    // Pacote: a versão Debian (a revisão conta). Compilado: a do aplicativo.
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
    qCInfo(SURR_APP) << "verificação automática de atualização" << (enabled ? "ligada" : "desligada");
    Q_EMIT statusChanged(statusJson());
}

void UpdateManager::checkNow()
{
    if (!d->probed) {
        return; // a partida ainda está descobrindo a instalação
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
            // "Procurar agora" mostra na própria página; o aviso é do automático.
            const QDateTime now = QDateTime::currentDateTimeUtc();
            if (!manual && d->automatic
                && UpdatePolicy::shouldNotify(d->available, d->settings->updateSkippedVersion(),
                                              d->settings->updateNotifiedVersion(), d->settings->updateNotifiedAt(), now)) {
                d->tray->notifyUpdateAvailable(d->available, QStringLiteral(SURR_VERSION_STRING), d->packaged);
                d->settings->setUpdateNotifiedVersion(d->available);
                d->settings->setUpdateNotifiedAt(now);
                d->settings->save();
            }
            qCInfo(SURR_APP) << "versão nova disponível:" << d->available;
            setState(QStringLiteral("available"));
            break;
        }
        case UpdateCheck::Outcome::Failed:
            ++d->failures;
            d->code = r.code;
            d->message = r.message;
            qCInfo(SURR_APP) << "verificação de atualização falhou:" << r.code;
            // Uma falha passageira não apaga a versão nova já encontrada.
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
    // Uma verificação de fundo em andamento perde a vez: o check abaixo a
    // substitui, e a resposta dela nunca chega. Sem soltar a marca, o runCheck
    // acharia que ainda há uma em andamento e o horário pararia de vez.
    d->checking = false;
    d->code.clear();
    d->message.clear();
    d->received = 0;
    d->total = 0;
    setState(QStringLiteral("preparing"));
    // Procura de novo antes de baixar: entre a última verificação (de hora em
    // hora) e o clique pode ter saído uma versão mais nova, e o Atualizar
    // instala sempre a mais nova publicada naquele instante (escolha do
    // Daniel na prova humana da 0.9, 2026-12-03).
    d->checker->check(installedVersion(), [this](const UpdateCheck &r) {
        d->checkedAt = QDateTime::currentDateTimeUtc();
        switch (r.outcome) {
        case UpdateCheck::Outcome::Available:
            if (r.latestVersion != d->available) {
                qCInfo(SURR_APP) << "na hora do clique, a mais nova é" << r.latestVersion << "(era" << d->available
                                 << ")";
            }
            d->available = r.latestVersion;
            d->release = r.release;
            d->tray->setUpdateAvailable(d->available);
            break;
        case UpdateCheck::Outcome::UpToDate:
            // A versão avisada saiu do ar: nada a instalar.
            qCInfo(SURR_APP) << "na hora do clique, nenhuma versão mais nova publicada";
            d->tray->notify(QStringLiteral("Surr"),
                            QStringLiteral("A versão %1 não está mais publicada. O Surr continua na versão atual.")
                                .arg(d->available));
            d->available.clear();
            d->release = {};
            d->tray->setUpdateAvailable(QString());
            setState(QStringLiteral("up-to-date"));
            scheduleNext();
            return;
        case UpdateCheck::Outcome::Failed:
            // Sem a confirmação de agora, vale a versão já conferida (assinada,
            // com SHA-256 fixo no manifesto); se a rede caiu, o download diz.
            qCInfo(SURR_APP) << "na hora do clique, a verificação falhou:" << r.code << "; segue com a"
                             << d->available;
            break;
        }
        const QString dir = cacheRoot() + QLatin1Char('/') + d->release.manifest.version;
        qCInfo(SURR_APP) << "preparando a atualização para" << d->release.manifest.packageVersion;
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
