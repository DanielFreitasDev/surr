#include "GlobalShortcutManager.h"
#include "PortalTypes.h"
#include "Settings.h"

#include <QFile>
#include <QTemporaryDir>

#include <QTest>

using namespace surr;

/**
 * The shortcut list sent to the portal. Each new shortcut makes KDE ask the
 * user; with the optional ones off (the default), the list must be exactly the
 * 0.1.0 one, otherwise an update would open a dialog nobody asked for.
 */
class ShortcutListTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaultListIsTheOneFrom010();
    void optionalShortcutsAppendOnlyWhenEnabled();
    void freshSettingsGiveThe010List();
};

void ShortcutListTest::defaultListIsTheOneFrom010()
{
    const PortalShortcutList list =
        GlobalShortcutManager::buildShortcutList(QStringLiteral("Pause"), false, false);
    // The 0.1.0 list, built here by hand from the code at the pre-plano-0.2
    // tag (GlobalShortcutManager::bindShortcuts).
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.first().id, QStringLiteral("dictate"));
    QVariantMap expected;
    expected.insert(QStringLiteral("description"), QStringLiteral("Hold to dictate"));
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
    // The first one stays identical in every combination.
    QCOMPARE(both.first().meta,
             GlobalShortcutManager::buildShortcutList(QStringLiteral("Pause"), false, false).first().meta);
}

void ShortcutListTest::freshSettingsGiveThe010List()
{
    // The real defaults, read from a surrrc that does not exist: it is what an
    // update finds in someone who never opened the new options.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(dir.path()));
    Settings fresh;
    QVERIFY(!fresh.postProcessShortcutEnabled());
    QVERIFY(!fresh.cancelShortcutEnabled());
    const auto list = GlobalShortcutManager::buildShortcutList(fresh.preferredTrigger(),
                                                                fresh.postProcessShortcutEnabled(),
                                                                fresh.cancelShortcutEnabled());
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.first().id, QStringLiteral("dictate"));
    QCOMPARE(list.first().meta.value(QStringLiteral("preferred_trigger")).toString(), QStringLiteral("Pause"));
}

QTEST_GUILESS_MAIN(ShortcutListTest)
#include "ShortcutListTest.moc"
