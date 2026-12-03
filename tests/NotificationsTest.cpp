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
 * Cada notificação do surr acha o seu evento no notifyrc do repositório.
 *
 * Da 0.1 à 0.8, nenhuma achava: o KNotification procurava o Surr.notifyrc (o
 * nome do app) e o arquivo é o surr.notifyrc. Sem o evento, o KDE descarta a
 * notificação sem aviso; a prova humana da atualização pegou (2026-12-03).
 * Nada aqui chega ao D-Bus: o KNotifyConfig só lê o arquivo, e o ctest aponta
 * o barramento de sessão para lugar nenhum.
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
    const QString events = m_dir.filePath(QStringLiteral("dados/knotifications6"));
    QVERIFY(QDir().mkpath(events));
    QVERIFY(QFile::copy(QStringLiteral(SURR_SOURCE_DIR "/data/surr.notifyrc"),
                        events + QStringLiteral("/surr.notifyrc")));
    // Só o notifyrc do repositório conta: nem o instalado, nem uma cópia velha
    // na pasta do usuário, nem a configuração pessoal das notificações.
    qputenv("XDG_DATA_DIRS", m_dir.filePath(QStringLiteral("dados")).toUtf8());
    qputenv("XDG_DATA_HOME", m_dir.filePath(QStringLiteral("usuario")).toUtf8());
    qputenv("XDG_CONFIG_HOME", m_dir.filePath(QStringLiteral("config")).toUtf8());
    // O nome do app é o do daemon e o do supervisor (monta o nome do D-Bus).
    QCoreApplication::setApplicationName(QStringLiteral("Surr"));
}

void NotificationsTest::everyEventIsFound()
{
    // Evento novo entra no notifyrc, no NotificationEvent e nesta lista.
    for (const NotificationEvent event : {NotificationEvent::Notice, NotificationEvent::Error, NotificationEvent::Update}) {
        const std::unique_ptr<KNotification> notification(newNotification(event));
        const KNotifyConfig config(notification->appName(), notification->eventId());
        QVERIFY2(config.isValid(), qPrintable(notification->appName() + QLatin1Char('/') + notification->eventId()));
        QCOMPARE(config.readEntry(QStringLiteral("Action")), QStringLiteral("Popup"));
        // O cabeçalho da notificação mostra o ícone do app, lido do [Global].
        QCOMPARE(config.readGlobalEntry(QStringLiteral("IconName")), QStringLiteral(SURR_APP_ID));
    }
}

void NotificationsTest::theApplicationNameAloneFindsNothing()
{
    // O teste distingue: pelo nome do app, como era até a 0.8, o mesmo evento
    // não é achado.
    QCOMPARE(QCoreApplication::applicationName(), QStringLiteral("Surr"));
    QVERIFY(!KNotifyConfig(QCoreApplication::applicationName(), QStringLiteral("update")).isValid());
}

void NotificationsTest::everyNotificationIsBornInTheHelper()
{
    // Um KNotification criado à mão volta a procurar o Surr.notifyrc: toda
    // notificação passa pelo newNotification().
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
