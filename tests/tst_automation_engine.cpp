#include "application/automation_engine.h"
#include "domain/automation.h"
#include "domain/ports/application_launcher.h"
#include "infrastructure/automation_repository.h"
#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <algorithm>
#include <functional>

namespace {

class FakeLauncher final : public ApplicationLauncher {
  public:
    void launch(const LaunchEntry& entry, std::function<void(LaunchResult)> callback) override {
        targets.append(entry.desktopId);
        callback({LaunchStatus::Launched, QStringLiteral("iniciado")});
    }

    void cancel() override {}

    QStringList targets;
};

AutomationAction action(const QString& type, const QString& target = {}, int delayMs = 0) {
    AutomationAction result;
    result.id = type + QStringLiteral("-id");
    result.type = type;
    result.target = target;
    result.delayMs = delayMs;
    return result;
}

Automation automation(const QString& trigger, const QList<AutomationAction>& actions) {
    Automation result;
    result.id = QStringLiteral("automation-1");
    result.workspaceId = QStringLiteral("ws-1");
    result.name = QStringLiteral("Sequência de teste");
    result.trigger = trigger;
    result.enabled = true;
    result.actions = actions;
    return result;
}

} // namespace

class AutomationEngineTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void initTestCase() {
        qRegisterMetaType<AutomationRun>();
    }

    void sequenceWithDelayRunsInOrder() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(nullptr, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        (void)engine.run(automation(QStringLiteral("manual"),
                                    {action(QStringLiteral("delay"), {}, 30),
                                     action(QStringLiteral("launch"), QStringLiteral("app-1")),
                                     action(QStringLiteral("delay"), {}, 20),
                                     action(QStringLiteral("launch"), QStringLiteral("app-2"))}));

        QTRY_COMPARE(finished.count(), 1);
        const AutomationRun run = finished.at(0).at(0).value<AutomationRun>();
        QCOMPARE(run.status, QStringLiteral("Completed"));
        QCOMPARE(run.log.size(), 4);
        QVERIFY(run.log.at(0).startsWith(QStringLiteral("delay:")));
        QVERIFY(run.log.at(1).contains(QStringLiteral("app-1")));
        QVERIFY(run.log.at(2).startsWith(QStringLiteral("delay:")));
        QVERIFY(run.log.at(3).contains(QStringLiteral("app-2")));
        QCOMPARE(launcher.targets, (QStringList{QStringLiteral("app-1"), QStringLiteral("app-2")}));
        QVERIFY(!run.startedAt.isNull());
        QVERIFY(!run.finishedAt.isNull());
    }

    void cancellationStopsAndLogsCancelled() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(nullptr, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);
        const QString runId = engine.run(automation(
            QStringLiteral("manual"), {action(QStringLiteral("delay"), {}, 200),
                                       action(QStringLiteral("launch"), QStringLiteral("app-3"))}));
        QVERIFY(!runId.isEmpty());
        QTimer::singleShot(10, &engine, [&engine, runId] { engine.cancel(runId); });

        QTRY_COMPARE(finished.count(), 1);
        const AutomationRun run = finished.at(0).at(0).value<AutomationRun>();
        QCOMPARE(run.id, runId);
        QCOMPARE(run.status, QStringLiteral("Cancelled"));
        QVERIFY(run.log.contains(QStringLiteral("Cancelado pelo utilizador.")));
        QTest::qWait(250);
        QVERIFY(launcher.targets.isEmpty());
    }

    void unknownActionFailsWithoutExecuting() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(nullptr, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        (void)engine.run(automation(QStringLiteral("manual"),
                                    {action(QStringLiteral("rm -rf /"), QStringLiteral("app-4"))}));

        QTRY_COMPARE(finished.count(), 1);
        const AutomationRun run = finished.at(0).at(0).value<AutomationRun>();
        QCOMPARE(run.status, QStringLiteral("Failed"));
        QVERIFY(run.log.at(0).contains(QStringLiteral("acção desconhecida")));
        QVERIFY(launcher.targets.isEmpty());
    }

    void triggerWithoutConsentIsRefused() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(nullptr, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);
        const Automation timed = automation(
            QStringLiteral("timer"), {action(QStringLiteral("launch"), QStringLiteral("app-5"))});

        (void)engine.run(timed);
        QTRY_COMPARE(finished.count(), 1);
        const AutomationRun refused = finished.at(0).at(0).value<AutomationRun>();
        QCOMPARE(refused.status, QStringLiteral("Refused"));
        QVERIFY(refused.log.at(0).contains(QStringLiteral("consentimento")));
        QVERIFY(launcher.targets.isEmpty());

        (void)engine.run(timed, {}, true);
        QTRY_COMPARE(finished.count(), 2);
        const AutomationRun allowed = finished.at(1).at(0).value<AutomationRun>();
        QCOMPARE(allowed.status, QStringLiteral("Completed"));
        QCOMPARE(launcher.targets, (QStringList{QStringLiteral("app-5")}));
    }

    void setDesktopRequiresConfirmation() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        AutomationEngine engine(nullptr, nullptr, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);
        const Automation sequence = automation(
            QStringLiteral("manual"), {action(QStringLiteral("setDesktop"), QStringLiteral("3"))});

        (void)engine.run(sequence);
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(finished.at(0).at(0).value<AutomationRun>().log.at(0).contains(
            QStringLiteral("confirmação")));
    }

    void historyIsPersistedAndBounded() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("engine.sqlite3"));
        Database database(path);
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(nullptr, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);
        QString firstId;
        QString lastId;
        for (int index = 0; index < AutomationRepository::kMaxRuns + 5; ++index) {
            const QString id = engine.run(automation(QStringLiteral("manual"), {}));
            if (index == 0) {
                firstId = id;
            }
            lastId = id;
        }
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), AutomationRepository::kMaxRuns + 5, 10000);
        QCOMPARE(engine.history().size(), AutomationRepository::kMaxRuns);

        Database secondConnection(path);
        QVERIFY2(secondConnection.initialize(&error), qPrintable(error));
        AutomationRepository reloaded(&secondConnection);
        QVERIFY2(reloaded.initialize(&error), qPrintable(error));
        const QList<AutomationRun> stored = reloaded.history(&error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(stored.size(), AutomationRepository::kMaxRuns);
        QVERIFY(stored.at(0).id == lastId);
        QVERIFY(!stored.at(0).status.isEmpty());
        QVERIFY(std::none_of(stored.cbegin(), stored.cend(),
                             [&firstId](const AutomationRun& run) { return run.id == firstId; }));
    }

    void savesAndRunsSavedAutomation() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Sequências"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);
        const QString id = engine.saveAutomation(
            workspace->id, {}, QStringLiteral("Arranque"), QStringLiteral("manual"),
            {QStringLiteral("launch|app-9|0"), QStringLiteral("delay||250")});
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));
        QVERIFY(engine.saveError().isEmpty());

        const QVariantList saved = engine.savedAutomations(workspace->id);
        QCOMPARE(saved.size(), 1);
        QCOMPARE(saved.constFirst().toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Arranque"));
        const QList<Automation> stored = repository.automations(workspace->id, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(stored.size(), 1);
        QCOMPARE(stored.first().actions.size(), 2);
        QCOMPARE(stored.first().actions.at(0).target, QStringLiteral("app-9"));
        QCOMPARE(stored.first().actions.at(1).delayMs, 250);

        QVERIFY(!engine.runSaved(workspace->id, id, false).isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
        QCOMPARE(launcher.targets, QStringList({QStringLiteral("app-9")}));

        QVERIFY(engine
                    .saveAutomation(workspace->id, id, QStringLiteral("Inválida"),
                                    QStringLiteral("manual"), {QStringLiteral("launch|../evil|0")})
                    .isEmpty());
        QVERIFY(!engine.saveError().isEmpty());
        QCOMPARE(repository.automations(workspace->id, &error).size(), 1);
    }

    void delayActionRejectsTarget() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Atrasos"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);

        QVERIFY(engine
                    .saveAutomation(workspace->id, {}, QStringLiteral("Inválida"),
                                    QStringLiteral("manual"), {QStringLiteral("delay|app-7|100")})
                    .isEmpty());
        QVERIFY(!engine.saveError().isEmpty());
        QCOMPARE(repository.automations(workspace->id, &error).size(), 0);

        QVERIFY(!engine
                     .saveAutomation(workspace->id, {}, QStringLiteral("Válida"),
                                     QStringLiteral("manual"), {QStringLiteral("delay||100")})
                     .isEmpty());
        QVERIFY(engine.saveError().isEmpty());
        QCOMPARE(repository.automations(workspace->id, &error).size(), 1);
    }

    void editingPreservesLegacyAutomationConfiguration() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Preservação"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        AutomationVariable variable;
        variable.id = QStringLiteral("var-1");
        variable.name = QStringLiteral("alvo");
        variable.kind = AutomationVariableKind::Path;
        variable.value = QStringLiteral("/home/user/alvo");
        AutomationCondition condition;
        condition.id = QStringLiteral("cond-1");
        condition.variableName = QStringLiteral("alvo");
        condition.op = AutomationConditionOp::IsSet;

        Automation legacy;
        legacy.id = QStringLiteral("legacy-id");
        legacy.workspaceId = workspace->id;
        legacy.name = QStringLiteral("Legada");
        legacy.trigger = QStringLiteral("manual");
        legacy.enabled = false;
        legacy.actions = {action(QStringLiteral("delay"), QString(), 100)};
        legacy.variables = {variable};
        legacy.conditions = {condition};
        legacy.grantedPermissions = {QStringLiteral("setDesktop")};
        legacy.permissionsVersion = 0;
        legacy.triggerPath = QStringLiteral("/home/user/entrada");
        legacy.triggerIntervalMs = 60000;
        legacy.consentGiven = true;
        legacy.consentRevision = 5;
        legacy.consentRevisionAtGrant = 5;
        QVERIFY2(repository.saveAutomation(legacy, &error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, nullptr);
        const QString id =
            engine.saveAutomation(workspace->id, legacy.id, QStringLiteral("Novo nome"),
                                  QStringLiteral("manual"), {QStringLiteral("delay||100")});
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));
        QCOMPARE(id, legacy.id);

        const Automation edited = repository.automations(workspace->id, &error).constFirst();
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(edited.name, QStringLiteral("Novo nome"));
        QVERIFY(!edited.enabled);
        QCOMPARE(edited.permissionsVersion, 0);
        QCOMPARE(edited.grantedPermissions, QStringList{QStringLiteral("setDesktop")});
        QCOMPARE(edited.variables.size(), 1);
        QCOMPARE(edited.variables.first().id, QStringLiteral("var-1"));
        QCOMPARE(edited.conditions.size(), 1);
        QCOMPARE(edited.conditions.first().id, QStringLiteral("cond-1"));
        QCOMPARE(edited.triggerPath, legacy.triggerPath);
        QCOMPARE(edited.triggerIntervalMs, 60000);
        QVERIFY(edited.consentGiven);
        QCOMPARE(edited.consentRevision, 5ULL);
        QCOMPARE(edited.consentRevisionAtGrant, 5);
        QCOMPARE(edited.actions.first().delayMs, 100);

        const QString changedId =
            engine.saveAutomation(workspace->id, legacy.id, QStringLiteral("Novo nome"),
                                  QStringLiteral("sessionStart"), {QStringLiteral("delay||100")});
        QVERIFY2(!changedId.isEmpty(), qPrintable(engine.saveError()));
        const Automation changed = repository.automations(workspace->id, &error).constFirst();
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(changed.trigger, QStringLiteral("sessionstart"));
        QCOMPARE(changed.consentRevision, 6ULL);
        QCOMPARE(changed.consentRevisionAtGrant, -1);
        QCOMPARE(changed.permissionsVersion, 0);
        QCOMPARE(changed.variables.size(), 1);
    }
};

QTEST_MAIN(AutomationEngineTest)

#include "tst_automation_engine.moc"
