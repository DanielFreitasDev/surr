#include "Notifications.h"

#include <KNotifyConfig>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace surr;

/**
 * Each surr notification finds its event in the repository's notifyrc.
 *
 * From 0.1 to 0.8 none did: KNotification looked for Surr.notifyrc (the app
 * name) and the file is surr.notifyrc. Without the event, KDE silently drops
 * the notification; the manual update check caught it (2026-12-03). Nothing
 * here reaches D-Bus: KNotifyConfig only reads the file, and ctest points the
 * session bus nowhere.
 */
class NotificationsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void everyEventIsFound();
    void theApplicationNameAloneFindsNothing();
    void everyNotificationIsBornInTheHelper();

private:
    QTemporaryDir m_dir;
};

void NotificationsTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    const QString events = m_dir.filePath(QStringLiteral("data/knotifications6"));
    QVERIFY(QDir().mkpath(events));
    QVERIFY(QFile::copy(QStringLiteral(SURR_SOURCE_DIR "/data/surr.notifyrc"),
                        events + QStringLiteral("/surr.notifyrc")));
    // Only the repository's notifyrc counts: not the installed one, not an old
    // copy in the user's folder, not the personal notification configuration.
    qputenv("XDG_DATA_DIRS", m_dir.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_DATA_HOME", m_dir.filePath(QStringLiteral("user")).toUtf8());
    qputenv("XDG_CONFIG_HOME", m_dir.filePath(QStringLiteral("config")).toUtf8());
    // The app name is the daemon's and the supervisor's (it builds the D-Bus name).
    QCoreApplication::setApplicationName(QStringLiteral("Surr"));
}

void NotificationsTest::everyEventIsFound()
{
    // A new event goes into the notifyrc, into NotificationEvent and into this list.
    for (const NotificationEvent event : {NotificationEvent::Notice, NotificationEvent::Error, NotificationEvent::Update}) {
        const std::unique_ptr<KNotification> notification(newNotification(event));
        const KNotifyConfig config(notification->appName(), notification->eventId());
        QVERIFY2(config.isValid(), qPrintable(notification->appName() + QLatin1Char('/') + notification->eventId()));
        QCOMPARE(config.readEntry(QStringLiteral("Action")), QStringLiteral("Popup"));
        // The notification header shows the app icon, read from [Global].
        QCOMPARE(config.readGlobalEntry(QStringLiteral("IconName")), QStringLiteral(SURR_APP_ID));
    }
}

void NotificationsTest::theApplicationNameAloneFindsNothing()
{
    // The test tells them apart: by the app name, as it was until 0.8, the
    // same event is not found.
    QCOMPARE(QCoreApplication::applicationName(), QStringLiteral("Surr"));
    QVERIFY(!KNotifyConfig(QCoreApplication::applicationName(), QStringLiteral("update")).isValid());
}

void NotificationsTest::everyNotificationIsBornInTheHelper()
{
    // A hand-made KNotification goes back to looking for Surr.notifyrc: every
    // notification goes through newNotification().
    static const QRegularExpression handMade(
        QStringLiteral(R"(new\s+KNotification\b|KNotification::event\b|\bKNotification\s+\w+\s*[({])"));
    QStringList offenders;
    for (const QString &root : {QStringLiteral("src"), QStringLiteral("helper"), QStringLiteral("tools")}) {
        QDirIterator it(QStringLiteral(SURR_SOURCE_DIR "/") + root, {QStringLiteral("*.cpp"), QStringLiteral("*.h")},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            if (path.endsWith(QStringLiteral("/src/ui/Notifications.h"))) {
                continue;
            }
            QFile file(path);
            QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(path));
            if (QString::fromUtf8(file.readAll()).contains(handMade)) {
                offenders << path;
            }
        }
    }
    QVERIFY2(offenders.isEmpty(), qPrintable(offenders.join(QLatin1Char(' '))));
}

QTEST_GUILESS_MAIN(NotificationsTest)
#include "NotificationsTest.moc"
