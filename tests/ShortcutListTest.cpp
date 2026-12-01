#include "GlobalShortcutManager.h"
#include "PortalTypes.h"

#include <QTest>

using namespace surr;

/**
 * A lista de atalhos enviada ao portal. Cada atalho novo faz o KDE perguntar
 * ao usuário; com os opcionais desligados (o padrão), a lista tem de ser
 * exatamente a da 0.1.0, senão uma atualização abriria um diálogo sem ninguém
 * ter pedido.
 */
class ShortcutListTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaultListIsTheOneFrom010();
    void optionalShortcutsAppendOnlyWhenEnabled();
};

void ShortcutListTest::defaultListIsTheOneFrom010()
{
    const PortalShortcutList list =
        GlobalShortcutManager::buildShortcutList(QStringLiteral("Pause"), false, false);
    // A lista da 0.1.0, montada aqui à mão a partir do código da tag
    // pre-plano-0.2 (GlobalShortcutManager::bindShortcuts).
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.first().id, QStringLiteral("dictate"));
    QVariantMap expected;
    expected.insert(QStringLiteral("description"), QStringLiteral("Segurar para ditar"));
    expected.insert(QStringLiteral("preferred_trigger"), QStringLiteral("Pause"));
    QCOMPARE(list.first().meta, expected);
}

void ShortcutListTest::optionalShortcutsAppendOnlyWhenEnabled()
{
    const auto withRefine = GlobalShortcutManager::buildShortcutList(QStringLiteral("Pause"), true, false);
    QCOMPARE(withRefine.size(), 2);
    QCOMPARE(withRefine.at(1).id, QStringLiteral("dictate_refine"));
    QVERIFY(!withRefine.at(1).meta.contains(QStringLiteral("preferred_trigger")));
    const auto both = GlobalShortcutManager::buildShortcutList(QStringLiteral("Pause"), true, true);
    QCOMPARE(both.size(), 3);
    QCOMPARE(both.at(2).id, QStringLiteral("cancel"));
    // O primeiro continua idêntico em todas as combinações.
    QCOMPARE(both.first().meta,
             GlobalShortcutManager::buildShortcutList(QStringLiteral("Pause"), false, false).first().meta);
}

QTEST_GUILESS_MAIN(ShortcutListTest)
#include "ShortcutListTest.moc"
