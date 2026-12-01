// Menu da bandeja (F6.5, F10.2): cada item existe, dispara o sinal certo e
// reflete o estado. O ícone não é registrado (visible = false): o teste nunca
// põe nada na bandeja do usuário.
#include "TrayIcon.h"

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
    void oldItemsStay()
    {
        TrayIcon tray(nullptr, false);
        // Os da 0.1.0 continuam lá.
        for (const char *t : {"Configurações…", "Autorizar colagem automática…", "Iniciar com a sessão", "Sair"}) {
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

        QAction *copyAction = find(tray.menu(), QStringLiteral("Copiar última transcrição"));
        QVERIFY(copyAction);
        // Sem transcrição ainda, o item fica apagado.
        QVERIFY(!copyAction->isEnabled());
        tray.setLastTranscriptionAvailable(true);
        QVERIFY(copyAction->isEnabled());
        copyAction->trigger();
        QCOMPARE(copy.count(), 1);

        find(tray.menu(), QStringLiteral("Histórico…"))->trigger();
        QCOMPARE(history.count(), 1);
        find(tray.menu(), QStringLiteral("Transcrever arquivo…"))->trigger();
        QCOMPARE(file.count(), 1);

        QAction *pauseAction = find(tray.menu(), QStringLiteral("Pausar o histórico"));
        QVERIFY(pauseAction && pauseAction->isCheckable());
        pauseAction->trigger();
        QCOMPARE(pause.count(), 1);
        QCOMPARE(pause.at(0).at(0).toBool(), true);
        // Refletir o estado vindo de fora não dispara o sinal de novo.
        tray.setHistoryPaused(false);
        QVERIFY(!pauseAction->isChecked());
        QCOMPARE(pause.count(), 1);
    }

    void serviceAndModelLines()
    {
        TrayIcon tray(nullptr, false);
        tray.setProviderName(QStringLiteral("Local"));
        QVERIFY(find(tray.menu(), QStringLiteral("Serviço: Local")));
        tray.setModelState(QStringLiteral("Modelo carregado (Vulkan)"));
        QAction *model = find(tray.menu(), QStringLiteral("Modelo carregado (Vulkan)"));
        QVERIFY(model && model->isVisible() && !model->isEnabled());
        // Fora do Local, a linha some.
        tray.setModelState(QString());
        QVERIFY(!model->isVisible());
    }
};

QTEST_MAIN(TrayMenuTest)
#include "TrayMenuTest.moc"
