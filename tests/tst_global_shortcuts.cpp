#include "application/global_shortcut_manager.h"

#include <QAction>
#include <QKeySequence>
#include <QSignalSpy>
#include <QUuid>
#include <QtTest>

namespace {

QString uniqueWorkspaceId() {
    return QStringLiteral("tst-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString actionName(const QString& workspaceId) {
    return QStringLiteral("linux-context-workspace-") + workspaceId;
}

QString sequence(int functionKey) {
    return QStringLiteral("Ctrl+Alt+Shift+F%1").arg(functionKey);
}

QString canonical(const QString& value) {
    return QKeySequence::fromString(value, QKeySequence::PortableText)
        .toString(QKeySequence::PortableText);
}

class ConflictingManager final : public GlobalShortcutManager {
  public:
    bool externalConflict = true;

  protected:
    [[nodiscard]] bool isGlobalShortcutAvailable(const QKeySequence& keySequence,
                                                 const QString& component) const override {
        return !externalConflict &&
               GlobalShortcutManager::isGlobalShortcutAvailable(keySequence, component);
    }
};

} // namespace

class GlobalShortcutsTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void registerReadChangeClear();
    void duplicateInsideAppRejected();
    void externalConflictRejected();
    void activationRequestedWithoutServiceCall();
    void syncRemovesMissingAndArchived();
    void emptySequenceRejected();
};

void GlobalShortcutsTest::registerReadChangeClear() {
    GlobalShortcutManager manager;
    const QString id = uniqueWorkspaceId();
    manager.sync({id});

    QVERIFY(manager.workspaceIds().contains(id));
    QVERIFY(manager.shortcut(id).isEmpty());

    QSignalSpy changedSpy(&manager, &GlobalShortcutManager::shortcutChanged);
    QVERIFY(manager.setShortcut(id, sequence(20)));
    QCOMPARE(manager.shortcut(id), canonical(sequence(20)));

    QVERIFY(manager.setShortcut(id, sequence(21)));
    QCOMPARE(manager.shortcut(id), canonical(sequence(21)));
    QCOMPARE(changedSpy.count(), 2);
    QCOMPARE(changedSpy.at(1).at(0).toString(), id);

    QVERIFY(manager.clearShortcut(id));
    QVERIFY(manager.shortcut(id).isEmpty());
    QCOMPARE(changedSpy.count(), 3);
    QCOMPARE(changedSpy.at(2).at(1).toString(), QString());
}

void GlobalShortcutsTest::duplicateInsideAppRejected() {
    GlobalShortcutManager manager;
    const QString first = uniqueWorkspaceId();
    const QString second = uniqueWorkspaceId();
    manager.sync({first, second});

    QVERIFY(manager.setShortcut(first, sequence(22)));
    QVERIFY(!manager.setShortcut(second, sequence(22)));
    QVERIFY(manager.shortcut(second).isEmpty());
    QVERIFY(!manager.errorMessage().isEmpty());

    // A sequência livre continua a poder ser atribuída ao segundo contexto.
    QVERIFY(manager.setShortcut(second, sequence(23)));
    QCOMPARE(manager.shortcut(second), canonical(sequence(23)));
}

void GlobalShortcutsTest::externalConflictRejected() {
    ConflictingManager manager;
    const QString id = uniqueWorkspaceId();
    manager.sync({id});

    QVERIFY(!manager.setShortcut(id, sequence(24)));
    QVERIFY(manager.shortcut(id).isEmpty());
    QVERIFY(!manager.errorMessage().isEmpty());
    QVERIFY(manager.findChild<QAction*>(actionName(id)) != nullptr);
}

void GlobalShortcutsTest::activationRequestedWithoutServiceCall() {
    GlobalShortcutManager manager;
    const QString id = uniqueWorkspaceId();
    manager.sync({id});

    QAction* action = manager.findChild<QAction*>(actionName(id));
    QVERIFY(action != nullptr);
    QCOMPARE(action->objectName(), actionName(id));

    QSignalSpy activationSpy(&manager, &GlobalShortcutManager::globalActivationRequested);
    action->trigger();
    QCOMPARE(activationSpy.count(), 1);
    QCOMPARE(activationSpy.takeFirst().at(0).toString(), id);
}

void GlobalShortcutsTest::syncRemovesMissingAndArchived() {
    const QString kept = uniqueWorkspaceId();
    const QString removed = uniqueWorkspaceId();
    const QString archived = uniqueWorkspaceId();

    {
        GlobalShortcutManager manager;
        manager.sync({kept, removed, archived});
        QVERIFY(manager.setShortcut(kept, sequence(25)));
        QVERIFY(manager.setShortcut(removed, sequence(26)));
        QVERIFY(manager.setShortcut(archived, sequence(27)));

        // "removed" deixou de existir e "archived" passou a arquivado: ambos saem do sync.
        manager.sync({kept});
        QCOMPARE(manager.workspaceIds(), QStringList({kept}));
        QVERIFY(manager.shortcut(removed).isEmpty());
        QVERIFY(manager.shortcut(archived).isEmpty());
        QVERIFY(manager.findChild<QAction*>(actionName(removed)) == nullptr);
        QVERIFY(manager.findChild<QAction*>(actionName(archived)) == nullptr);
        QCOMPARE(manager.shortcut(kept), canonical(sequence(25)));
    }

    // removeAllShortcuts no destructor: um novo manager com o mesmo objectName não recupera a
    // sequência.
    {
        GlobalShortcutManager manager;
        manager.sync({kept, removed, archived});
        QVERIFY(manager.shortcut(kept).isEmpty());
        QVERIFY(manager.shortcut(removed).isEmpty());
        QVERIFY(manager.shortcut(archived).isEmpty());
    }
}

void GlobalShortcutsTest::emptySequenceRejected() {
    GlobalShortcutManager manager;
    const QString id = uniqueWorkspaceId();
    manager.sync({id});
    QVERIFY(manager.setShortcut(id, sequence(28)));
    QVERIFY(!manager.setShortcut(id, QString()));
    QVERIFY(!manager.setShortcut(id, QStringLiteral("Ctrl+Alt+NotAKey")));
    QCOMPARE(manager.shortcut(id), canonical(sequence(28)));
}

QTEST_MAIN(GlobalShortcutsTest)

#include "tst_global_shortcuts.moc"
