#include "application/global_shortcut_manager.h"

#include <QAction>
#include <QCoreApplication>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QScopeGuard>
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

bool liveGlobalAccelAvailable() {
    QDBusInterface bus(QStringLiteral("org.freedesktop.DBus"),
                       QStringLiteral("/org/freedesktop/DBus"),
                       QStringLiteral("org.freedesktop.DBus"));
    const QDBusReply<QStringList> names = bus.call(QStringLiteral("ListNames"));
    return names.isValid() && names.value().contains(QStringLiteral("org.kde.kglobalaccel"));
}

// Costura de registo/leitura em memória: os casos que não dependem do daemon correm sem ele.
class SeamManager final : public GlobalShortcutManager {
  public:
    bool externalConflict = false;
    bool keepsNothing = false;

  protected:
    [[nodiscard]] bool isGlobalShortcutAvailable(const QKeySequence&,
                                                 const QString&) const override {
        return !externalConflict;
    }
    bool registerShortcut(QAction* action, const QKeySequence& sequence) override {
        if (!keepsNothing) {
            store().insert(action->objectName(), {sequence});
        }
        return true;
    }
    [[nodiscard]] QList<QKeySequence> storedShortcut(QAction* action) const override {
        return keepsNothing ? QList<QKeySequence>() : store().value(action->objectName());
    }
    void autoloadShortcut(QAction*) override {}
    void removeStoredShortcuts(QAction* action) override {
        store().remove(action->objectName());
    }

  private:
    // Partilhado entre managers para simular a persistência do daemon entre arranques.
    static QHash<QString, QList<QKeySequence>>& store() {
        static QHash<QString, QList<QKeySequence>> sequences;
        return sequences;
    }
};

} // namespace

class GlobalShortcutsTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void registerReadChangeClear();
    void duplicateInsideAppRejected();
    void externalConflictRejected();
    void unchangedSequenceIsNotAConflict();
    void cachedSequenceStillRequiresKGlobalAccelValidation();
    void keptSequenceIsReadBack();
    void activationRequestedWithoutServiceCall();
    void dbusDispatchRequestsActivation();
    void restoredShortcutPersistsWithoutConflict();
    void syncRemovesMissingAndArchived();
    void emptySequenceRejected();
};

void GlobalShortcutsTest::registerReadChangeClear() {
    SeamManager manager;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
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
    SeamManager manager;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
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
    SeamManager manager;
    manager.externalConflict = true;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
    const QString id = uniqueWorkspaceId();
    manager.sync({id});

    QVERIFY(!manager.setShortcut(id, sequence(24)));
    QVERIFY(manager.shortcut(id).isEmpty());
    QVERIFY(!manager.errorMessage().isEmpty());
    QVERIFY(manager.findChild<QAction*>(actionName(id)) != nullptr);
}

void GlobalShortcutsTest::unchangedSequenceIsNotAConflict() {
    SeamManager manager;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
    const QString id = uniqueWorkspaceId();
    manager.sync({id});
    QVERIFY(manager.setShortcut(id, sequence(29)));

    // Mesmo já cacheada, a sequência volta a ser validada; com o KGlobalAccel a confirmar
    // a posse, o registo permanece idempotente.
    QSignalSpy changedSpy(&manager, &GlobalShortcutManager::shortcutChanged);
    QVERIFY(manager.setShortcut(id, sequence(29)));
    QVERIFY(manager.errorMessage().isEmpty());
    QCOMPARE(manager.shortcut(id), canonical(sequence(29)));
    QCOMPARE(changedSpy.count(), 1);
}

void GlobalShortcutsTest::cachedSequenceStillRequiresKGlobalAccelValidation() {
    SeamManager manager;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
    const QString id = uniqueWorkspaceId();
    manager.sync({id});
    QVERIFY(manager.setShortcut(id, sequence(33)));
    QCOMPARE(manager.shortcut(id), canonical(sequence(33)));

    // Mudança externa enquanto a app corre: o daemon deixa de confirmar a posse da tecla
    // cacheada, pelo que a mesma sequência já não pode ser aceite pelo cache.
    manager.externalConflict = true;
    manager.keepsNothing = true;
    QVERIFY(!manager.setShortcut(id, sequence(33)));
    QCOMPARE(manager.errorMessage(),
             QStringLiteral("Essa sequência está ocupada por outra aplicação."));

    // Mesmo com disponibilidade confirmada, a leitura do valor gravado pode falhar.
    manager.externalConflict = false;
    manager.keepsNothing = true;
    QVERIFY(!manager.setShortcut(id, sequence(33)));
    QCOMPARE(manager.errorMessage(),
             QStringLiteral("Não foi possível registar a sequência global."));
}

void GlobalShortcutsTest::keptSequenceIsReadBack() {
    SeamManager manager;
    manager.keepsNothing = true;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
    const QString id = uniqueWorkspaceId();
    manager.sync({id});

    QVERIFY(!manager.setShortcut(id, sequence(30)));
    QVERIFY(manager.shortcut(id).isEmpty());
    QVERIFY(!manager.errorMessage().isEmpty());
}

void GlobalShortcutsTest::activationRequestedWithoutServiceCall() {
    SeamManager manager;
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

void GlobalShortcutsTest::dbusDispatchRequestsActivation() {
    if (!liveGlobalAccelAvailable()) {
        QSKIP("Serviço org.kde.kglobalaccel ausente: o despacho D-Bus exige o daemon do KDE.");
    }
    GlobalShortcutManager manager;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
    const QString id = uniqueWorkspaceId();
    manager.sync({id});
    QVERIFY(manager.setShortcut(id, sequence(31)));

    // O daemon considera a nossa própria tecla ocupada; ainda assim, a re-registação
    // idempotente deve confirmar a posse pelo valor gravado.
    QVERIFY(manager.setShortcut(id, sequence(31)));
    QVERIFY(manager.errorMessage().isEmpty());

    QDBusInterface accel(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/kglobalaccel"),
                         QStringLiteral("org.kde.KGlobalAccel"));
    QVERIFY(accel.isValid());
    const QDBusReply<QDBusObjectPath> pathReply =
        accel.call(QStringLiteral("getComponent"), QCoreApplication::applicationName());
    QVERIFY2(pathReply.isValid(), qPrintable(pathReply.error().message()));

    QDBusInterface component(QStringLiteral("org.kde.kglobalaccel"), pathReply.value().path(),
                             QStringLiteral("org.kde.kglobalaccel.Component"));
    QVERIFY(component.isValid());

    QSignalSpy activationSpy(&manager, &GlobalShortcutManager::globalActivationRequested);
    const QDBusReply<void> invoked =
        component.call(QStringLiteral("invokeShortcut"), actionName(id));
    QVERIFY2(invoked.isValid(), qPrintable(invoked.error().message()));
    QTRY_COMPARE(activationSpy.count(), 1);
    QCOMPARE(activationSpy.takeFirst().at(0).toString(), id);
}

void GlobalShortcutsTest::restoredShortcutPersistsWithoutConflict() {
    if (!liveGlobalAccelAvailable()) {
        QSKIP("Serviço org.kde.kglobalaccel ausente: a persistência real exige o daemon do KDE.");
    }
    const QString id = uniqueWorkspaceId();
    const QString key = sequence(32);
    {
        GlobalShortcutManager manager;
        QSignalSpy errors(&manager, &GlobalShortcutManager::errorMessageChanged);
        manager.sync({id});
        QVERIFY(manager.setShortcut(id, key));
        QCOMPARE(manager.shortcut(id), canonical(key));
        QCOMPARE(errors.count(), 0);
    }

    // O destructor não desregista: um novo manager com o mesmo objectName deve recuperar a tecla.
    {
        GlobalShortcutManager manager;
        const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
        QSignalSpy errors(&manager, &GlobalShortcutManager::errorMessageChanged);
        manager.sync({id});
        QCOMPARE(manager.shortcut(id), canonical(key));
        QVERIFY(manager.errorMessage().isEmpty());
        QCOMPARE(errors.count(), 0);
    }
}

void GlobalShortcutsTest::syncRemovesMissingAndArchived() {
    const QString kept = uniqueWorkspaceId();
    const QString removed = uniqueWorkspaceId();
    const QString archived = uniqueWorkspaceId();

    {
        SeamManager manager;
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

    {
        SeamManager manager;
        const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
        manager.sync({kept, removed, archived});
        QCOMPARE(manager.shortcut(kept), canonical(sequence(25)));
        QVERIFY(manager.shortcut(removed).isEmpty());
        QVERIFY(manager.shortcut(archived).isEmpty());
    }
}

void GlobalShortcutsTest::emptySequenceRejected() {
    SeamManager manager;
    const auto cleanup = qScopeGuard([&manager]() { manager.unregisterAll(); });
    const QString id = uniqueWorkspaceId();
    manager.sync({id});
    QVERIFY(manager.setShortcut(id, sequence(28)));
    QVERIFY(!manager.setShortcut(id, QString()));
    QVERIFY(!manager.setShortcut(id, QStringLiteral("Ctrl+Alt+NotAKey")));
    QCOMPARE(manager.shortcut(id), canonical(sequence(28)));
}

QTEST_MAIN(GlobalShortcutsTest)

#include "tst_global_shortcuts.moc"
