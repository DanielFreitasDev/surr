// The tray menu (F6.5, F10.2): every item exists, fires the right signal and
// reflects the state. The icon is not registered (visible = false): the test
// never puts anything in the user's tray.
#include "InterfaceLanguage.h"
#include "TrayIcon.h"

#include <KLocalizedString>

#include <QAction>
#include <QMenu>
#include <QSignalSpy>
#include <QTest>

using namespace surr;

class TrayMenuTest : public QObject
{
    Q_OBJECT
private:
    static QAction *find(QMenu *menu, const QString &text)
    {
        for (QAction *a : menu->actions()) {
            if (a->text() == text) {
                return a;
            }
        }
        return nullptr;
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("surr"));
        InterfaceLanguage::registerCatalogs();
    }

    void oldItemsStay()
    {
        TrayIcon tray(nullptr, false);
        // The 0.1.0 ones are still there.
        for (const char *t : {"Settings…", "Authorize automatic paste…", "Start with the session", "Quit"}) {
            QVERIFY2(find(tray.menu(), QString::fromUtf8(t)), t);
        }
    }

    void newItemsEmitTheirSignals()
    {
        TrayIcon tray(nullptr, false);
        QSignalSpy copy(&tray, &TrayIcon::copyLastRequested);
        QSignalSpy history(&tray, &TrayIcon::historyRequested);
        QSignalSpy file(&tray, &TrayIcon::fileRequested);
        QSignalSpy pause(&tray, &TrayIcon::historyPauseToggled);

        QAction *copyAction = find(tray.menu(), QStringLiteral("Copy last transcription"));
        QVERIFY(copyAction);
        // With no transcription yet, the item is grayed out.
        QVERIFY(!copyAction->isEnabled());
        tray.setLastTranscriptionAvailable(true);
        QVERIFY(copyAction->isEnabled());
        copyAction->trigger();
        QCOMPARE(copy.count(), 1);

        find(tray.menu(), QStringLiteral("History…"))->trigger();
        QCOMPARE(history.count(), 1);
        find(tray.menu(), QStringLiteral("Transcribe file…"))->trigger();
        QCOMPARE(file.count(), 1);

        QAction *pauseAction = find(tray.menu(), QStringLiteral("Pause history"));
        QVERIFY(pauseAction && pauseAction->isCheckable());
        pauseAction->trigger();
        QCOMPARE(pause.count(), 1);
        QCOMPARE(pause.at(0).at(0).toBool(), true);
        // Reflecting a state that comes from outside does not fire the signal again.
        tray.setHistoryPaused(false);
        QVERIFY(!pauseAction->isChecked());
        QCOMPARE(pause.count(), 1);
    }

    void serviceAndModelLines()
    {
        TrayIcon tray(nullptr, false);
        tray.setProviderName(QStringLiteral("Local"));
        QVERIFY(find(tray.menu(), QStringLiteral("Service: Local")));
        tray.setModelState(QStringLiteral("Model loaded (Vulkan)"));
        QAction *model = find(tray.menu(), QStringLiteral("Model loaded (Vulkan)"));
        QVERIFY(model && model->isVisible() && !model->isEnabled());
        // Outside Local mode, the line goes away.
        tray.setModelState(QString());
        QVERIFY(!model->isVisible());
    }

    // 0.10: switching the interface language rewrites every fixed text, and the
    // texts that depend on the state keep their values.
    void retranslatesInPlace()
    {
        TrayIcon tray(nullptr, false);
        tray.setProviderName(QStringLiteral("Groq"));
        tray.setUpdateAvailable(QStringLiteral("1.2.3"));
        InterfaceLanguage::apply(QStringLiteral("pt_BR"));
        if (!InterfaceLanguage::canTranslate()) {
            QSKIP("C/POSIX locale and no UTF-8 locale installed: gettext cannot translate here");
        }
        tray.retranslate();
        QVERIFY(find(tray.menu(), QStringLiteral("Sair")));
        QVERIFY(find(tray.menu(), QStringLiteral("Serviço: Groq")));
        QVERIFY(find(tray.menu(), QStringLiteral("Atualizar para a versão 1.2.3…")));
        InterfaceLanguage::apply(QStringLiteral("es"));
        tray.retranslate();
        QVERIFY(find(tray.menu(), QStringLiteral("Salir")));
        QVERIFY(find(tray.menu(), QStringLiteral("Servicio: Groq")));
        InterfaceLanguage::apply(QStringLiteral("en_US"));
        tray.retranslate();
        QVERIFY(find(tray.menu(), QStringLiteral("Quit")));
    }
};

QTEST_MAIN(TrayMenuTest)
#include "TrayMenuTest.moc"
