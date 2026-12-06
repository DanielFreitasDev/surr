#include "ModelStore.h"

#include "SurrDebug.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSet>
#include <QStandardPaths>

#include <cstdio>
#include <thread>

namespace surr {

namespace {
constexpr const char *kVerifiedFile = ".verificados.json";

/// Runs @p fn on the main thread, if the owner still exists.
template <typename Fn>
void onMainThread(QPointer<QObject> owner, Fn fn)
{
    QMetaObject::invokeMethod(QCoreApplication::instance(), [owner, fn] {
        if (owner) {
            fn();
        }
    }, Qt::QueuedConnection);
}
} // namespace

QString sha256OfFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) {
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}

struct ModelStore::Private {
    ModelCatalog catalog;
    QString dir;
    QHash<QString, State> states;
    QSet<QString> downloading;
    QStringList custom;
    /// file → "size:mtime" already checked
    QJsonObject verified;

    QString verifiedPath() const { return dir + QLatin1Char('/') + QLatin1String(kVerifiedFile); }

    void loadVerified()
    {
        QFile f(verifiedPath());
        if (f.open(QIODevice::ReadOnly)) {
            verified = QJsonDocument::fromJson(f.readAll()).object();
        }
    }
    void saveVerified() const
    {
        QFile f(verifiedPath());
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            f.write(QJsonDocument(verified).toJson(QJsonDocument::Compact));
        }
    }
    static QString stamp(const QFileInfo &fi)
    {
        return QStringLiteral("%1:%2").arg(fi.size()).arg(fi.lastModified().toMSecsSinceEpoch());
    }
};

ModelStore::ModelStore(ModelCatalog catalog, QString directory, QObject *parent)
    : QObject(parent), d(new Private)
{
    d->catalog = std::move(catalog);
    d->dir = std::move(directory);
}

ModelStore::~ModelStore() { delete d; }

QString ModelStore::defaultDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/surr/models");
}

QString ModelStore::stateName(State state)
{
    switch (state) {
    case State::Absent:
        return QStringLiteral("absent");
    case State::Downloading:
        return QStringLiteral("downloading");
    case State::Verifying:
        return QStringLiteral("verifying");
    case State::Ready:
        return QStringLiteral("ready");
    case State::Corrupt:
        return QStringLiteral("corrupt");
    }
    return QStringLiteral("absent");
}

QString ModelStore::directory() const { return d->dir; }
const ModelCatalog &ModelStore::catalog() const { return d->catalog; }

QString ModelStore::filePath(const QString &id) const
{
    if (const ModelEntry *e = d->catalog.find(id)) {
        return d->dir + QLatin1Char('/') + e->file;
    }
    if (ModelCatalog::safeFileName(id)) {
        return d->dir + QLatin1Char('/') + id;
    }
    return {};
}

ModelStore::State ModelStore::state(const QString &id) const
{
    if (d->downloading.contains(id)) {
        return State::Downloading;
    }
    if (d->custom.contains(id)) {
        return State::Ready;
    }
    return d->states.value(id, State::Absent);
}

QString ModelStore::readyPath(const QString &id) const
{
    return state(id) == State::Ready ? filePath(id) : QString();
}

QStringList ModelStore::customModels() const { return d->custom; }

void ModelStore::refresh()
{
    // 0700: the folder holds what the user chose to download, and the history
    // lives next to it.
    QDir().mkpath(d->dir);
    QFile::setPermissions(d->dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    d->loadVerified();

    QSet<QString> catalogFiles;
    for (const ModelEntry &e : d->catalog.models()) {
        catalogFiles.insert(e.file);
        if (d->downloading.contains(e.id)) {
            continue;
        }
        const QFileInfo fi(filePath(e.id));
        State next;
        if (!fi.exists()) {
            next = State::Absent;
        } else if (fi.size() != e.bytes) {
            next = State::Corrupt;
        } else if (d->verified.value(e.file).toString() == Private::stamp(fi)) {
            next = State::Ready;
        } else {
            next = State::Verifying;
        }
        if (d->states.value(e.id, State::Absent) != next || next == State::Verifying) {
            const bool wasVerifying = d->states.value(e.id) == State::Verifying;
            d->states.insert(e.id, next);
            Q_EMIT stateChanged(e.id, next);
            if (next == State::Verifying && !wasVerifying) {
                verifyAsync(e.id);
            }
        }
    }

    d->custom.clear();
    const QStringList files = QDir(d->dir).entryList({QStringLiteral("*.gguf")}, QDir::Files);
    for (const QString &f : files) {
        if (!catalogFiles.contains(f) && ModelCatalog::safeFileName(f)) {
            d->custom << f;
        }
    }
}

void ModelStore::verifyAsync(const QString &id)
{
    const ModelEntry *e = d->catalog.find(id);
    if (!e) {
        return;
    }
    const QString path = filePath(id);
    const QString expected = e->sha256;
    const QString file = e->file;
    QPointer<QObject> owner(this);
    std::thread([owner, this, id, path, expected, file] {
        const QString actual = sha256OfFile(path);
        onMainThread(owner, [this, id, path, expected, actual, file] {
            if (d->downloading.contains(id)) {
                return;
            }
            const bool ok = !actual.isEmpty() && actual == expected;
            if (ok) {
                d->verified.insert(file, Private::stamp(QFileInfo(path)));
                d->saveVerified();
            } else {
                qCWarning(SURR_ENGINE) << "model" << id << "has a SHA-256 different from the catalog";
            }
            const State next = ok ? State::Ready : State::Corrupt;
            d->states.insert(id, next);
            Q_EMIT stateChanged(id, next);
        });
    }).detach();
}

bool ModelStore::remove(const QString &id)
{
    if (d->downloading.contains(id)) {
        return false;
    }
    const QString path = filePath(id);
    if (path.isEmpty()) {
        return false;
    }
    QFile::remove(path);
    QFile::remove(path + QStringLiteral(".part"));
    if (const ModelEntry *e = d->catalog.find(id)) {
        d->verified.remove(e->file);
        d->saveVerified();
        d->states.insert(id, State::Absent);
    } else {
        d->custom.removeAll(id);
    }
    Q_EMIT stateChanged(id, State::Absent);
    return !QFile::exists(path);
}

void ModelStore::importFile(const QString &sourcePath)
{
    const qint64 size = QFileInfo(sourcePath).size();
    const ModelEntry *match = nullptr;
    for (const ModelEntry &e : d->catalog.models()) {
        if (e.bytes == size) {
            match = &e;
            break;
        }
    }
    if (!match) {
        // Always asynchronous, like the success path: the caller connects the
        // signal and only then returns to the event loop (measured in the probe:
        // emitted right here, the notice arrived before the loop existed and the
        // probe got stuck).
        QPointer<QObject> owner(this);
        onMainThread(owner, [this] {
            Q_EMIT imported(QString(), false, QStringLiteral("the size does not match any catalog model"));
        });
        return;
    }
    const QString id = match->id, expected = match->sha256, file = match->file;
    const QString target = filePath(id);
    QDir().mkpath(d->dir);
    QPointer<QObject> owner(this);
    std::thread([owner, this, id, expected, file, sourcePath, target] {
        // Sum before copying: a wrong file never reaches the folder.
        const QString actual = sha256OfFile(sourcePath);
        bool ok = actual == expected;
        QString message;
        if (ok) {
            const QString tmp = target + QStringLiteral(".part");
            QFile::remove(tmp);
            ok = QFile::copy(sourcePath, tmp)
                && QFile::setPermissions(tmp, QFileDevice::ReadOwner | QFileDevice::WriteOwner)
                && std::rename(QFile::encodeName(tmp).constData(), QFile::encodeName(target).constData()) == 0;
            message = ok ? QStringLiteral("copied and checked") : QStringLiteral("copy failed");
        } else {
            message = QStringLiteral("SHA-256 does not match the catalog");
        }
        onMainThread(owner, [this, id, ok, message, target, file] {
            if (ok) {
                d->verified.insert(file, Private::stamp(QFileInfo(target)));
                d->saveVerified();
                d->states.insert(id, State::Ready);
                Q_EMIT stateChanged(id, State::Ready);
            }
            Q_EMIT imported(id, ok, message);
        });
    }).detach();
}

void ModelStore::setDownloading(const QString &id, bool downloading)
{
    if (downloading) {
        d->downloading.insert(id);
        Q_EMIT stateChanged(id, State::Downloading);
        return;
    }
    d->downloading.remove(id);
    d->states.remove(id);
    refresh();
    Q_EMIT stateChanged(id, state(id));
}

void ModelStore::markVerified(const QString &id)
{
    const ModelEntry *e = d->catalog.find(id);
    const QFileInfo fi(filePath(id));
    if (!e || !fi.exists()) {
        return;
    }
    // The caller (the downloader) has just checked the sum while streaming:
    // there is no reason to reread the whole file.
    d->loadVerified();
    d->verified.insert(e->file, Private::stamp(fi));
    d->saveVerified();
}

} // namespace surr
