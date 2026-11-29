#include "application/automation_engine.h"
#include "domain/automation.h"
#include "domain/ports/application_launcher.h"
#include "infrastructure/automation_repository.h"
#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QDir>
#include <QMetaObject>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>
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
    result.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    result.workspaceId = QStringLiteral("ws-1");
    result.name = QStringLiteral("Sequência de teste");
    result.trigger = trigger;
    result.enabled = true;
    result.actions = actions;
    return result;
}

AutomationVariable variable(const QString& name, AutomationVariableKind kind,
                            const QString& value) {
    AutomationVariable result;
    result.id = name + QStringLiteral("-id");
    result.name = name;
    result.kind = kind;
    result.value = value;
    return result;
}

AutomationCondition condition(const QString& id, const QString& variableName,
                              AutomationConditionOp op, const QString& value = {}) {
    AutomationCondition result;
    result.id = id;
    result.variableName = variableName;
    result.op = op;
    result.value = value;
    return result;
}

QStringList encode(const AutomationAction& value) {
    return {QStringList{value.type, value.target, QString::number(value.delayMs),
                        value.conditions.join(u','), value.requiredPermissions.join(u','),
                        value.confirmBeforeRun ? QStringLiteral("1") : QStringLiteral("0")}
                .join(u'|')};
}

const AutomationRun* findRun(const QList<AutomationRun>& runs, const QString& id) {
    for (const AutomationRun& run : runs) {
        if (run.id == id) {
            return &run;
        }
    }
    return nullptr;
}

QVariantMap draftMap(const QString& name, const QString& trigger, int interval = 0,
                     bool consent = false) {
    QVariantMap result;
    result.insert(QStringLiteral("name"), name);
    result.insert(QStringLiteral("trigger"), trigger);
    if (interval > 0) {
        result.insert(QStringLiteral("triggerIntervalMs"), interval);
    }
    result.insert(QStringLiteral("consentGiven"), consent);
    return result;
}

struct EngineFixture final {
    EngineFixture() {
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        QVERIFY2(history.initialize(&error), qPrintable(error));
    }

    QTemporaryDir directory;
    Database database{directory.filePath(QStringLiteral("engine.sqlite3"))};
    AutomationRepository history{&database};
    FakeLauncher launcher;
    AutomationEngine engine{nullptr, &launcher, &history};
};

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
        engine.setCooldownMs(0);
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

    void refusedRunDoesNotConsumeCooldown() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Cooldown"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        const QString firstId = engine.saveAutomation(
            workspace->id, {}, QStringLiteral("Inicial"), QStringLiteral("manual"),
            encode(action(QStringLiteral("launch"), QStringLiteral("app-inicial"))));
        QVERIFY2(!firstId.isEmpty(), qPrintable(engine.saveError()));
        (void)engine.runSaved(workspace->id, firstId, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));

        Automation disabled =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-recusada"))});
        disabled.workspaceId = workspace->id;
        disabled.enabled = false;
        QVERIFY2(repository.saveAutomation(disabled, &error), qPrintable(error));

        (void)engine.runSaved(workspace->id, disabled.id, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const AutomationRun refusedRun = finished.at(1).at(0).value<AutomationRun>();
        QCOMPARE(refusedRun.status, QStringLiteral("Refused"));
        QVERIFY(refusedRun.log.join(u' ').contains(QStringLiteral("desactivada")));

        disabled.enabled = true;
        disabled.actions = {action(QStringLiteral("launch"), QStringLiteral("app-final"))};
        QVERIFY2(repository.saveAutomation(disabled, &error), qPrintable(error));

        (void)engine.runSaved(workspace->id, disabled.id, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        const AutomationRun thirdRun = finished.at(2).at(0).value<AutomationRun>();
        QVERIFY(thirdRun.status != QStringLiteral("Refused"));
        QVERIFY(!thirdRun.log.join(u' ').contains(QStringLiteral("cooldown")));
        QCOMPARE(launcher.targets,
                 (QStringList{QStringLiteral("app-inicial"), QStringLiteral("app-final")}));
    }

    void refusalCallbackIsInvoked() {
        EngineFixture fixture;
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        int callbacks = 0;
        const auto countCallback = [&callbacks](const AutomationRun&) { ++callbacks; };

        Automation disabled =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-recusada"))});
        disabled.enabled = false;
        const QString disabledId = fixture.engine.run(disabled, countCallback);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(callbacks, 1);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Refused"));
        QVERIFY(!disabledId.isEmpty());

        const Automation timed =
            automation(QStringLiteral("timer"), {action(QStringLiteral("delay"), {}, 1)});
        const QString consentId = fixture.engine.run(timed, countCallback);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QCOMPARE(callbacks, 2);
        QCOMPARE(finished.at(1).at(0).value<AutomationRun>().status, QStringLiteral("Refused"));
        QVERIFY(!consentId.isEmpty());

        // A recusa por cooldown também deve invocar o callback do chamador.
        const QString startedId =
            fixture.engine.run(timed, QStringLiteral("cooldown-chave"), {}, true);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        QVERIFY(!startedId.isEmpty());
        QCOMPARE(finished.at(2).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));

        int cooldownCallbacks = 0;
        const auto countCooldownCallback = [&cooldownCallbacks](const AutomationRun&) {
            ++cooldownCallbacks;
        };
        const QString cooldownId = fixture.engine.run(timed, QStringLiteral("cooldown-chave"),
                                                      countCooldownCallback, true);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        QCOMPARE(cooldownCallbacks, 1);
        QVERIFY(!cooldownId.isEmpty());
        const AutomationRun cooldownRefusal = finished.at(3).at(0).value<AutomationRun>();
        QCOMPARE(cooldownRefusal.status, QStringLiteral("Refused"));
        QVERIFY(cooldownRefusal.log.join(u' ').contains(QStringLiteral("cooldown")));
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

    void setDesktopAsksOnceEvenWithGenericConfirmation() {
        EngineFixture fixture;
        fixture.engine.setCooldownMs(0);
        int prompts = 0;
        fixture.engine.setConfirmationCallback([&prompts](const QString&) {
            ++prompts;
            return true;
        });
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        Automation sequence = automation(
            QStringLiteral("manual"), {action(QStringLiteral("setDesktop"), QStringLiteral("3"))});
        sequence.actions.first().confirmBeforeRun = true;

        (void)fixture.engine.run(sequence);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(prompts, 1);
        QVERIFY(finished.at(0).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("indisponível")));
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

    void substitutionResolvesAndRejectsUnknown() {
        EngineFixture fixture;
        fixture.engine.setCooldownMs(0);
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);

        Automation sequence =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("${alvo}"))});
        sequence.variables = {variable(QStringLiteral("alvo"), AutomationVariableKind::Text,
                                       QStringLiteral("app-10"))};

        (void)fixture.engine.run(sequence);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        const AutomationRun resolved = finished.at(0).at(0).value<AutomationRun>();
        QCOMPARE(resolved.status, QStringLiteral("Completed"));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-10")});

        Automation unknown = sequence;
        unknown.actions = {action(QStringLiteral("launch"), QStringLiteral("${inexistente}"))};
        (void)fixture.engine.run(unknown);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const AutomationRun failed = finished.at(1).at(0).value<AutomationRun>();
        QCOMPARE(failed.status, QStringLiteral("Failed"));
        QVERIFY(failed.log.join(u' ').contains(QStringLiteral("variável indefinida")));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-10")});

        Automation malformed = sequence;
        malformed.actions = {action(QStringLiteral("launch"), QStringLiteral("${}"))};
        (void)fixture.engine.run(malformed);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        const AutomationRun broken = finished.at(2).at(0).value<AutomationRun>();
        QCOMPARE(broken.status, QStringLiteral("Failed"));
        QVERIFY(broken.log.join(u' ').contains(QStringLiteral("variável malformada")));
    }

    void resolvedVariablesAreRevalidated() {
        EngineFixture fixture;
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        const QString home = QDir::homePath();

        const auto launchWith = [&](const AutomationVariable& value, const QString& target) {
            Automation sequence =
                automation(QStringLiteral("manual"), {action(QStringLiteral("launch"), target)});
            sequence.variables = {value};
            (void)fixture.engine.run(sequence);
        };
        const QString placeholder = QStringLiteral("${alvo}");
        const auto lastRun = [&finished]() { return finished.last().at(0).value<AutomationRun>(); };

        launchWith(variable(QStringLiteral("alvo"), AutomationVariableKind::Text,
                            QStringLiteral("../evil")),
                   placeholder);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(lastRun().status, QStringLiteral("Failed"));

        launchWith(variable(QStringLiteral("alvo"), AutomationVariableKind::Text,
                            QStringLiteral("app;rm")),
                   placeholder);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QCOMPARE(lastRun().status, QStringLiteral("Failed"));

        launchWith(
            variable(QStringLiteral("alvo"), AutomationVariableKind::Number, QStringLiteral("abc")),
            placeholder);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        QCOMPARE(lastRun().status, QStringLiteral("Failed"));

        launchWith(variable(QStringLiteral("alvo"), AutomationVariableKind::Path,
                            QStringLiteral("/etc/passwd")),
                   placeholder);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        QCOMPARE(lastRun().status, QStringLiteral("Failed"));

        launchWith(variable(QStringLiteral("alvo"), AutomationVariableKind::Path,
                            home + QStringLiteral("/../etc/passwd")),
                   placeholder);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 3000);
        QCOMPARE(lastRun().status, QStringLiteral("Failed"));

        launchWith(variable(QStringLiteral("alvo"), AutomationVariableKind::Path,
                            home + QStringLiteral("/alvo")),
                   placeholder);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 6, 3000);
        QCOMPARE(lastRun().status, QStringLiteral("Completed"));
        QCOMPARE(fixture.launcher.targets, QStringList{home + QStringLiteral("/alvo")});
    }

    void conditionsGateActionsAndEngineStateIsReadOnly() {
        EngineFixture fixture;
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);

        (void)fixture.engine.run(automation(QStringLiteral("manual"), {}));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));

        Automation sequence =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-a")),
                        action(QStringLiteral("launch"), QStringLiteral("app-b")),
                        action(QStringLiteral("launch"), QStringLiteral("app-c")),
                        action(QStringLiteral("launch"), QStringLiteral("app-d")),
                        action(QStringLiteral("launch"), QStringLiteral("${lc.lastActionIndex}"))});
        sequence.variables = {
            variable(QStringLiteral("modo"), AutomationVariableKind::Text, QStringLiteral("off")),
            variable(QStringLiteral("vazia"), AutomationVariableKind::Text, {}),
            variable(QStringLiteral("lc.lastRunStatus"), AutomationVariableKind::Text,
                     QStringLiteral("bogus"))};
        sequence.conditions = {
            condition(QStringLiteral("c-skip"), QStringLiteral("modo"),
                      AutomationConditionOp::Equals, QStringLiteral("on")),
            condition(QStringLiteral("c-status"), QStringLiteral("lc.lastRunStatus"),
                      AutomationConditionOp::Equals, QStringLiteral("Completed")),
            condition(QStringLiteral("c-index"), QStringLiteral("lc.lastActionIndex"),
                      AutomationConditionOp::Equals, QStringLiteral("2")),
            condition(QStringLiteral("c-set"), QStringLiteral("modo"),
                      AutomationConditionOp::IsSet),
            condition(QStringLiteral("c-unset"), QStringLiteral("vazia"),
                      AutomationConditionOp::IsUnset),
            condition(QStringLiteral("c-false"), QStringLiteral("lc.lastRunStatus"),
                      AutomationConditionOp::Equals, QStringLiteral("Failed"))};
        sequence.actions[0].conditions = {QStringLiteral("c-skip"), QStringLiteral("c-false")};
        sequence.actions[1].conditions = {QStringLiteral("c-status")};
        sequence.actions[2].conditions = {QStringLiteral("c-index")};
        sequence.actions[3].conditions = {QStringLiteral("c-set"), QStringLiteral("c-unset")};

        (void)fixture.engine.run(sequence);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const AutomationRun run = finished.at(1).at(0).value<AutomationRun>();
        QCOMPARE(run.status, QStringLiteral("Completed"));
        QCOMPARE(run.log.filter(QStringLiteral("acção ignorada: condição")).size(), 1);
        QCOMPARE(fixture.launcher.targets,
                 (QStringList{QStringLiteral("app-b"), QStringLiteral("app-c"),
                              QStringLiteral("app-d"), QStringLiteral("4")}));
    }

    void conditionValuesAreResolvedAndFailClosed() {
        EngineFixture fixture;
        fixture.engine.setCooldownMs(0);
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);

        Automation sequence = automation(
            QStringLiteral("manual"), {action(QStringLiteral("launch"), QStringLiteral("app-c1")),
                                       action(QStringLiteral("launch"), QStringLiteral("app-c2"))});
        sequence.variables = {
            variable(QStringLiteral("modo"), AutomationVariableKind::Text, QStringLiteral("on")),
            variable(QStringLiteral("esperado"), AutomationVariableKind::Text,
                     QStringLiteral("on"))};
        sequence.conditions = {
            condition(QStringLiteral("c1"), QStringLiteral("modo"), AutomationConditionOp::Equals,
                      QStringLiteral("${esperado}")),
            condition(QStringLiteral("c2"), QStringLiteral("modo"),
                      AutomationConditionOp::NotEquals, QStringLiteral("${esperado}"))};
        sequence.actions[0].conditions = {QStringLiteral("c1")};
        sequence.actions[1].conditions = {QStringLiteral("c2")};
        (void)fixture.engine.run(sequence);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        const AutomationRun run = finished.at(0).at(0).value<AutomationRun>();
        QCOMPARE(run.status, QStringLiteral("Completed"));
        QCOMPARE(run.log.filter(QStringLiteral("acção ignorada: condição")).size(), 1);
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-c1")});

        sequence.actions = {action(QStringLiteral("launch"), QStringLiteral("app-c3"))};
        sequence.conditions.append(condition(QStringLiteral("c3"), QStringLiteral("modo"),
                                             AutomationConditionOp::Equals,
                                             QStringLiteral("${inexistente}")));
        sequence.actions.first().conditions = {QStringLiteral("c3")};
        (void)fixture.engine.run(sequence);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const AutomationRun broken = finished.at(1).at(0).value<AutomationRun>();
        QCOMPARE(broken.status, QStringLiteral("Failed"));
        QVERIFY(broken.log.join(u' ').contains(QStringLiteral("variável indefinida")));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-c1")});
    }

    void permissionsFailClosedAndLegacyDesktopConfirmable() {
        EngineFixture fixture;
        fixture.engine.setCooldownMs(0);
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);

        Automation explicitAutomation = automation(
            QStringLiteral("manual"), {action(QStringLiteral("launch"), QStringLiteral("app-p1"))});
        explicitAutomation.actions.first().requiredPermissions = {QStringLiteral("launch")};
        explicitAutomation.grantedPermissions = {};
        explicitAutomation.permissionsVersion = 1;
        (void)fixture.engine.run(explicitAutomation);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Failed"));
        QVERIFY(finished.at(0).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("permissão recusada")));
        QVERIFY(fixture.launcher.targets.isEmpty());

        Automation granted = explicitAutomation;
        granted.grantedPermissions = {QStringLiteral("launch")};
        (void)fixture.engine.run(granted);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QCOMPARE(finished.at(1).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-p1")});

        Automation invalid = granted;
        invalid.actions.first().requiredPermissions = {QStringLiteral("sudo")};
        (void)fixture.engine.run(invalid);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        QCOMPARE(finished.at(2).at(0).value<AutomationRun>().status, QStringLiteral("Failed"));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-p1")});

        int confirmations = 0;
        fixture.engine.setConfirmationCallback([&confirmations](const QString&) {
            ++confirmations;
            return true;
        });
        Automation legacy = automation(QStringLiteral("manual"),
                                       {action(QStringLiteral("setDesktop"), QStringLiteral("3"))});
        legacy.permissionsVersion = 0;
        (void)fixture.engine.run(legacy);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        QCOMPARE(confirmations, 1);
        QVERIFY(!finished.at(3).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("sem confirmação")));

        Automation locked = legacy;
        locked.permissionsVersion = 1;
        locked.actions.first().requiredPermissions = {QStringLiteral("setDesktop")};
        (void)fixture.engine.run(locked);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 3000);
        QVERIFY(finished.at(4).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("permissão recusada")));
        QCOMPARE(confirmations, 1);

        Automation needsConfirmation = granted;
        needsConfirmation.actions.first().confirmBeforeRun = true;
        fixture.engine.setConfirmationCallback([](const QString&) { return false; });
        (void)fixture.engine.run(needsConfirmation);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 6, 3000);
        QVERIFY(finished.at(5).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("confirmação")));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-p1")});
    }

    void repeatWorksAfterEngineRestart() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("restart.sqlite3"));
        Database database(path);
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Reinício"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        QString completedId;
        {
            AutomationEngine engine(&repository, &launcher, &history);
            engine.setCooldownMs(0);
            QSignalSpy finished(&engine, &AutomationEngine::runFinished);
            const QString automationId = engine.saveAutomation(
                workspace->id, {}, QStringLiteral("Reiniciável"), QStringLiteral("manual"),
                encode(action(QStringLiteral("launch"), QStringLiteral("app-restart"))));
            QVERIFY2(!automationId.isEmpty(), qPrintable(engine.saveError()));
            completedId = engine.runSaved(workspace->id, automationId, false);
            QVERIFY(!completedId.isEmpty());
            QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
            QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status,
                     QStringLiteral("Completed"));

            const AutomationRun stored = history.history(&error).constFirst();
            QVERIFY2(error.isEmpty(), qPrintable(error));
            QCOMPARE(stored.sourceWorkspaceId, workspace->id);
            QCOMPARE(stored.sourceAutomationId, automationId);
            QVERIFY(engine.runHistory()
                        .constFirst()
                        .toMap()
                        .value(QStringLiteral("repeatable"))
                        .toBool());
        }

        Database reopened(path);
        QVERIFY2(reopened.initialize(&error), qPrintable(error));
        AutomationRepository reloadedHistory(&reopened);
        QVERIFY2(reloadedHistory.initialize(&error), qPrintable(error));
        WorkspaceRepository reloadedRepository(&reopened);
        QVERIFY2(reloadedRepository.initialize(&error), qPrintable(error));
        FakeLauncher relaunched;
        AutomationEngine restarted(&reloadedRepository, &relaunched, &reloadedHistory);
        restarted.setCooldownMs(0);
        QSignalSpy restartedFinished(&restarted, &AutomationEngine::runFinished);
        QVERIFY(restarted.runHistory()
                    .constFirst()
                    .toMap()
                    .value(QStringLiteral("repeatable"))
                    .toBool());
        const QString repeatedId = restarted.repeat(completedId);
        QVERIFY2(!repeatedId.isEmpty(), qPrintable(restarted.saveError()));
        QVERIFY(repeatedId != completedId);
        QTRY_COMPARE_WITH_TIMEOUT(restartedFinished.count(), 1, 3000);
        QCOMPARE(restartedFinished.at(0).at(0).value<AutomationRun>().status,
                 QStringLiteral("Completed"));
        QCOMPARE(relaunched.targets, QStringList{QStringLiteral("app-restart")});
    }

    void legacyHistoryWithoutSourceIsNotRepeatable() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("legacy.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));

        QSqlQuery insert(database.database());
        QVERIFY(insert.exec(QStringLiteral(
            "INSERT INTO automation_history (id, started_at, finished_at, status, log) VALUES "
            "('legado', '2024-01-01T00:00:00.000Z', '2024-01-01T00:00:01.000Z', 'Completed', "
            "'[]')")));

        FakeLauncher launcher;
        AutomationEngine engine(nullptr, &launcher, &history);
        QVERIFY(engine.repeat(QStringLiteral("legado")).isEmpty());
        QVERIFY2(engine.saveError().contains(QStringLiteral("origem")),
                 qPrintable(engine.saveError()));
        QVERIFY(
            !engine.runHistory().constFirst().toMap().value(QStringLiteral("repeatable")).toBool());
    }

    void repeatRequiresCompletedAndCreatesNewUuid() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace =
            repository.create(QStringLiteral("Identificadores"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        engine.setCooldownMs(0);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        const QString automationId = engine.saveAutomation(
            workspace->id, {}, QStringLiteral("Repetível"), QStringLiteral("manual"),
            encode(action(QStringLiteral("launch"), QStringLiteral("app-repeat"))));
        QVERIFY2(!automationId.isEmpty(), qPrintable(engine.saveError()));
        const QString completedId = engine.runSaved(workspace->id, automationId, false);
        QVERIFY(!completedId.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        const AutomationRun persisted = history.history(&error).constFirst();
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(persisted.sourceWorkspaceId, workspace->id);
        QCOMPARE(persisted.sourceAutomationId, automationId);

        const QString repeatedId = engine.repeat(completedId);
        QVERIFY2(!repeatedId.isEmpty(), qPrintable(engine.saveError()));
        QVERIFY(repeatedId != completedId);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QCOMPARE(finished.at(1).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
        QCOMPARE(launcher.targets,
                 (QStringList{QStringLiteral("app-repeat"), QStringLiteral("app-repeat")}));

        const QString failedId =
            engine.run(automation(QStringLiteral("manual"), {action(QStringLiteral("rm -rf /"))}));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        QVERIFY(engine.repeat(failedId).isEmpty());

        const QString refusedId = engine.run(
            automation(QStringLiteral("timer"), {action(QStringLiteral("delay"), {}, 1)}));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        QVERIFY(engine.repeat(refusedId).isEmpty());

        const QString cancelledId = engine.run(
            automation(QStringLiteral("manual"), {action(QStringLiteral("delay"), {}, 200)}));
        QTimer::singleShot(10, &engine, [&engine, cancelledId] { engine.cancel(cancelledId); });
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 3000);
        QVERIFY(engine.repeat(cancelledId).isEmpty());
        QVERIFY(engine.repeat(QStringLiteral("desconhecido")).isEmpty());
    }

    void guardedRunsEnforceReentrancyAndCooldown() {
        EngineFixture fixture;
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        const Automation busy =
            automation(QStringLiteral("manual"), {action(QStringLiteral("delay"), {}, 150)});

        const QString first = fixture.engine.run(busy, QStringLiteral("chave"));
        const QString second = fixture.engine.run(busy, QStringLiteral("chave"));
        QVERIFY(!first.isEmpty());
        QVERIFY(!second.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const QList<AutomationRun> runs = fixture.engine.history();
        const AutomationRun* firstRun = findRun(runs, first);
        const AutomationRun* secondRun = findRun(runs, second);
        QVERIFY(firstRun != nullptr);
        QVERIFY(secondRun != nullptr);
        QCOMPARE(firstRun->status, QStringLiteral("Completed"));
        QCOMPARE(secondRun->status, QStringLiteral("Refused"));
        QVERIFY(secondRun->log.join(u' ').contains(QStringLiteral("em curso")));

        QVERIFY(fixture.engine.repeat(first).isEmpty()); // cooldown de 5 s
        const QString draftFirst = fixture.engine.runDraft(
            QStringLiteral("ws-1"), QStringLiteral("Rascunho"), QStringLiteral("manual"),
            encode(action(QStringLiteral("delay"), {}, 150)), false,
            QStringLiteral("draft-estavel"));
        const QString draftSecond = fixture.engine.runDraft(
            QStringLiteral("ws-1"), QStringLiteral("Rascunho"), QStringLiteral("manual"),
            encode(action(QStringLiteral("delay"), {}, 150)), false,
            QStringLiteral("draft-estavel"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        const QList<AutomationRun> draftRuns = fixture.engine.history();
        const AutomationRun* draftOne = findRun(draftRuns, draftFirst);
        const AutomationRun* draftTwo = findRun(draftRuns, draftSecond);
        QVERIFY(draftOne != nullptr);
        QVERIFY(draftTwo != nullptr);
        QCOMPARE(draftOne->status, QStringLiteral("Completed"));
        QCOMPARE(draftTwo->status, QStringLiteral("Refused"));

        fixture.engine.setCooldownMs(0);
        // Um rascunho não tem registo gravado para releitura: a repetição é recusada.
        QVERIFY(fixture.engine.repeat(draftFirst).isEmpty());
        QVERIFY(fixture.engine.saveError().contains(QStringLiteral("rascunho")));
    }

    void repeatReevaluatesPermissionsAndConsent() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Repetição"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        engine.setCooldownMs(0);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        AutomationAction launch = action(QStringLiteral("launch"), QStringLiteral("app-retry"));
        launch.requiredPermissions = {QStringLiteral("launch")};
        const QString id = engine.saveAutomation(workspace->id, {}, QStringLiteral("Repetível"),
                                                 QStringLiteral("manual"), encode(launch));
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));

        const QString failedId = engine.runSaved(workspace->id, id, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Failed"));

        QList<Automation> stored = repository.automations(workspace->id, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        Automation granted = stored.constFirst();
        granted.grantedPermissions = {QStringLiteral("launch")};
        QVERIFY2(repository.saveAutomation(granted, &error), qPrintable(error));
        const QString completedId = engine.runSaved(workspace->id, id, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QCOMPARE(finished.at(1).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));

        stored = repository.automations(workspace->id, &error);
        Automation revoked = stored.constFirst();
        revoked.grantedPermissions = {};
        QVERIFY2(repository.saveAutomation(revoked, &error), qPrintable(error));
        const QString repeatedId = engine.repeat(completedId);
        QVERIFY(!repeatedId.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        QCOMPARE(finished.at(2).at(0).value<AutomationRun>().status, QStringLiteral("Failed"));
        QVERIFY(finished.at(2).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("permissão recusada")));

        const QString timerId = engine.saveAutomation(
            workspace->id, {}, QStringLiteral("Temporizado"), QStringLiteral("timer"),
            encode(action(QStringLiteral("delay"), {}, 1)));
        QVERIFY2(!timerId.isEmpty(), qPrintable(engine.saveError()));
        stored = repository.automations(workspace->id, &error);
        Automation consented = stored.constFirst();
        for (const Automation& candidate : stored) {
            if (candidate.id == timerId) {
                consented = candidate;
            }
        }
        consented.consentGiven = true;
        consented.consentRevisionAtGrant = static_cast<qint64>(consented.consentRevision);
        QVERIFY2(repository.saveAutomation(consented, &error), qPrintable(error));
        const QString consentedId = engine.runSaved(workspace->id, timerId, true);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        QCOMPARE(finished.at(3).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));

        // Consentimento actual revogado: o booleano da execução original não é reutilizado.
        stored = repository.automations(workspace->id, &error);
        Automation stale = stored.constFirst();
        for (const Automation& candidate : stored) {
            if (candidate.id == timerId) {
                stale = candidate;
            }
        }
        stale.consentRevisionAtGrant = -1;
        QVERIFY2(repository.saveAutomation(stale, &error), qPrintable(error));
        const QString repeatedTimer = engine.repeat(consentedId);
        QVERIFY(!repeatedTimer.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 3000);
        QCOMPARE(finished.at(4).at(0).value<AutomationRun>().status, QStringLiteral("Refused"));
        QVERIFY(finished.at(4).at(0).value<AutomationRun>().log.join(u' ').contains(
            QStringLiteral("consentimento")));

        // Revogar e voltar a consentir explicitamente permite repetir de novo.
        stored = repository.automations(workspace->id, &error);
        Automation regranted = stored.constFirst();
        for (const Automation& candidate : stored) {
            if (candidate.id == timerId) {
                regranted = candidate;
            }
        }
        regranted.consentGiven = true;
        regranted.consentRevisionAtGrant = static_cast<qint64>(regranted.consentRevision);
        QVERIFY2(repository.saveAutomation(regranted, &error), qPrintable(error));
        const QString reconsentedId = engine.repeat(consentedId);
        QVERIFY2(!reconsentedId.isEmpty(), qPrintable(engine.saveError()));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 6, 3000);
        QCOMPARE(finished.at(5).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
    }

    void encodedActionsPreservePermissionsAndConsentRevision() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Permissões"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        AutomationEngine engine(&repository, nullptr, nullptr);
        AutomationAction encoded = action(QStringLiteral("launch"), QStringLiteral("app-encoded"));
        encoded.conditions = {QStringLiteral("cond-1")};
        encoded.requiredPermissions = {QStringLiteral("launch")};
        encoded.confirmBeforeRun = true;
        const QString id = engine.saveAutomation(workspace->id, {}, QStringLiteral("Codificada"),
                                                 QStringLiteral("manual"), encode(encoded));
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));

        QList<Automation> stored = repository.automations(workspace->id, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        const Automation& first = stored.constFirst();
        QCOMPARE(first.actions.first().conditions, QStringList{QStringLiteral("cond-1")});
        QCOMPARE(first.actions.first().requiredPermissions, QStringList{QStringLiteral("launch")});
        QVERIFY(first.actions.first().confirmBeforeRun);
        const quint64 revision = first.consentRevision;

        QVERIFY(!engine
                     .saveAutomation(workspace->id, id, QStringLiteral("Renomeada"),
                                     QStringLiteral("manual"), encode(encoded))
                     .isEmpty());
        stored = repository.automations(workspace->id, &error);
        QCOMPARE(stored.constFirst().consentRevision, revision);
        QCOMPARE(stored.constFirst().actions.first().requiredPermissions,
                 QStringList{QStringLiteral("launch")});

        AutomationAction changed = encoded;
        changed.requiredPermissions = {QStringLiteral("openUrl")};
        QVERIFY(!engine
                     .saveAutomation(workspace->id, id, QStringLiteral("Renomeada"),
                                     QStringLiteral("manual"), encode(changed))
                     .isEmpty());
        stored = repository.automations(workspace->id, &error);
        QCOMPARE(stored.constFirst().consentRevision, revision + 1);
        QCOMPARE(stored.constFirst().actions.first().requiredPermissions,
                 QStringList{QStringLiteral("openUrl")});
    }

    void manualRunsAreGuardedByStableAutomationId() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Guarda"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        const Automation sequence =
            automation(QStringLiteral("manual"), {action(QStringLiteral("delay"), {}, 50)});
        const QString first = engine.run(sequence);
        const QString second = engine.run(sequence);
        QVERIFY(!first.isEmpty());
        QVERIFY(!second.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const QList<AutomationRun> runs = engine.history();
        const AutomationRun* firstRun = findRun(runs, first);
        const AutomationRun* secondRun = findRun(runs, second);
        QVERIFY(firstRun != nullptr);
        QVERIFY(secondRun != nullptr);
        QCOMPARE(firstRun->status, QStringLiteral("Completed"));
        QCOMPARE(secondRun->status, QStringLiteral("Refused"));
        QVERIFY(secondRun->log.join(u' ').contains(QStringLiteral("em curso")));

        const QString third = engine.run(sequence);
        QVERIFY(!third.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        const QList<AutomationRun> afterCooldown = engine.history();
        const AutomationRun* thirdRun = findRun(afterCooldown, third);
        QVERIFY(thirdRun != nullptr);
        QCOMPARE(thirdRun->status, QStringLiteral("Refused"));
        QVERIFY(thirdRun->log.join(u' ').contains(QStringLiteral("cooldown")));

        const QString savedId = engine.saveAutomation(
            workspace->id, {}, QStringLiteral("Guardada"), QStringLiteral("manual"),
            encode(action(QStringLiteral("delay"), {}, 50)));
        QVERIFY2(!savedId.isEmpty(), qPrintable(engine.saveError()));
        const QString savedFirst = engine.runSaved(workspace->id, savedId, false);
        const QString savedSecond = engine.runSaved(workspace->id, savedId, false);
        QVERIFY(!savedFirst.isEmpty());
        QVERIFY(!savedSecond.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 5, 3000);
        const QList<AutomationRun> savedRuns = engine.history();
        const AutomationRun* savedOne = findRun(savedRuns, savedFirst);
        const AutomationRun* savedTwo = findRun(savedRuns, savedSecond);
        QVERIFY(savedOne != nullptr);
        QVERIFY(savedTwo != nullptr);
        QCOMPARE(savedOne->status, QStringLiteral("Completed"));
        QCOMPARE(savedTwo->status, QStringLiteral("Refused"));
        QVERIFY(savedTwo->log.join(u' ').contains(QStringLiteral("em curso")));
    }

    void repeatRefusesWhenSourceUnavailable() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));

        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        engine.setCooldownMs(0);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);
        Automation deleted =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-gone"))});
        deleted.id = QStringLiteral("deleted-id");
        deleted.workspaceId = QStringLiteral("ws-1");
        const QString deletedRun = engine.run(deleted);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
        QVERIFY(engine.repeat(deletedRun).isEmpty());
        QCOMPARE(launcher.targets, QStringList{QStringLiteral("app-gone")});

        // Repositório não inicializado: a releitura devolve erro e a repetição não usa a cópia em
        // memória (que poderia ter permissões/consentimento antigos).
        WorkspaceRepository uninitialized(&database);
        AutomationEngine brokenEngine(&uninitialized, &launcher, &history);
        brokenEngine.setCooldownMs(0);
        QSignalSpy brokenFinished(&brokenEngine, &AutomationEngine::runFinished);
        Automation source =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-error"))});
        source.id = QStringLiteral("error-id");
        source.workspaceId = QStringLiteral("ws-1");
        const QString sourceRun = brokenEngine.run(source);
        QTRY_COMPARE_WITH_TIMEOUT(brokenFinished.count(), 1, 3000);
        QVERIFY(brokenEngine.repeat(sourceRun).isEmpty());
        QCOMPARE(launcher.targets,
                 (QStringList{QStringLiteral("app-gone"), QStringLiteral("app-error")}));
    }

    void emptyPermissionsRequireNoGrant() {
        EngineFixture fixture;
        fixture.engine.setCooldownMs(0);
        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);

        Automation sequence =
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-free"))});
        sequence.permissionsVersion = 1;
        sequence.grantedPermissions = {};
        QVERIFY(sequence.actions.first().requiredPermissions.isEmpty());
        (void)fixture.engine.run(sequence);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
        QCOMPARE(fixture.launcher.targets, QStringList{QStringLiteral("app-free")});
    }

    void draftValidationRejectsUnsafeFields() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Validação"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        AutomationEngine engine(&repository, nullptr, nullptr);
        const QStringList actions =
            encode(action(QStringLiteral("launch"), QStringLiteral("app-v")));
        QVariantMap valid = draftMap(QStringLiteral("Válida"), QStringLiteral("manual"));
        valid.insert(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("alvo")},
                                              {QStringLiteral("kind"), QStringLiteral("Text")},
                                              {QStringLiteral("value"), QStringLiteral("abc")}}});
        QVERIFY2(engine.validateAutomationDraft(valid, actions), qPrintable(engine.saveError()));
        QVERIFY(engine.saveError().isEmpty());

        const auto rejected = [&engine, &valid, &actions](const QString& key,
                                                          const QVariant& value) {
            QVariantMap invalid = valid;
            invalid.insert(key, value);
            return !engine.validateAutomationDraft(invalid, actions) &&
                   !engine.saveError().isEmpty();
        };
        QVERIFY(
            rejected(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("1alvo")},
                                              {QStringLiteral("kind"), QStringLiteral("Text")},
                                              {QStringLiteral("value"), QStringLiteral("abc")}}}));
        QVERIFY(
            rejected(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("alvo")},
                                              {QStringLiteral("kind"), QStringLiteral("Text")},
                                              {QStringLiteral("value"), QStringLiteral("a;b")}}}));
        QVERIFY(rejected(
            QStringLiteral("variables"),
            QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("conta")},
                                     {QStringLiteral("kind"), QStringLiteral("Number")},
                                     {QStringLiteral("value"), QStringLiteral("não-numero")}}}));
        QVERIFY(
            rejected(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("pasta")},
                                              {QStringLiteral("kind"), QStringLiteral("Path")},
                                              {QStringLiteral("value"), QStringLiteral("/etc")}}}));
        QVERIFY(rejected(
            QStringLiteral("conditions"),
            QVariantList{QVariantMap{{QStringLiteral("id"), QStringLiteral("c-1")},
                                     {QStringLiteral("variableName"), QStringLiteral("alvo")},
                                     {QStringLiteral("op"), QStringLiteral("Regex")},
                                     {QStringLiteral("value"), QString()}}}));
        QVERIFY(rejected(QStringLiteral("conditions"),
                         QVariantList{QVariantMap{
                             {QStringLiteral("id"), QStringLiteral("c-1")},
                             {QStringLiteral("variableName"), QStringLiteral("desconhecida")},
                             {QStringLiteral("op"), QStringLiteral("Equals")},
                             {QStringLiteral("value"), QString()}}}));
        QVERIFY(
            rejected(QStringLiteral("grantedPermissions"), QStringList{QStringLiteral("root")}));
        QVERIFY(rejected(QStringLiteral("triggerPath"), QStringLiteral("/etc/alvo.txt")));
        QVERIFY(!engine.validateAutomationDraft(
            draftMap(QStringLiteral("Temporizado"), QStringLiteral("timer"), 1000), actions));
        QVERIFY(!engine.saveError().isEmpty());
        QVERIFY(repository.automations(workspace->id, &error).isEmpty());
    }

    void draftValidationAcceptsPlaceholderConditionValue() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));

        AutomationEngine engine(nullptr, nullptr, nullptr);
        QVariantMap draft =
            draftMap(QStringLiteral("Condição com variável"), QStringLiteral("manual"));
        draft.insert(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("alvo")},
                                              {QStringLiteral("kind"), QStringLiteral("Text")},
                                              {QStringLiteral("value"), QStringLiteral("abc")}}});
        const QVariantMap conditionValue =
            QVariantMap{{QStringLiteral("id"), QStringLiteral("c-ph")},
                        {QStringLiteral("variableName"), QStringLiteral("alvo")},
                        {QStringLiteral("op"), QStringLiteral("Equals")},
                        {QStringLiteral("value"), QStringLiteral("${alvo}")}};
        draft.insert(QStringLiteral("conditions"), QVariantList{conditionValue});
        AutomationAction encoded = action(QStringLiteral("launch"), QStringLiteral("app-ph"));
        encoded.conditions = {QStringLiteral("c-ph")};

        QVERIFY2(engine.validateAutomationDraft(draft, encode(encoded)),
                 qPrintable(engine.saveError()));
        QVERIFY(engine.saveError().isEmpty());

        QVariantMap unsafe = conditionValue;
        unsafe.insert(QStringLiteral("value"), QStringLiteral("abc; rm"));
        QVariantMap invalid = draft;
        invalid.insert(QStringLiteral("conditions"), QVariantList{unsafe});
        QVERIFY(!engine.validateAutomationDraft(invalid, encode(encoded)));
        QVERIFY(!engine.saveError().isEmpty());
    }

    void overlongEncodedActionIsRejected() {
        AutomationEngine engine(nullptr, nullptr, nullptr);
        const QVariantMap draft = draftMap(QStringLiteral("Acção longa"), QStringLiteral("manual"));
        QVERIFY2(
            engine.validateAutomationDraft(draft, QStringList{QStringLiteral("launch|app|0|||0")}),
            qPrintable(engine.saveError()));
        QVERIFY(!engine.validateAutomationDraft(
            draft, QStringList{QStringLiteral("launch|app|0|||0|extra")}));
        QVERIFY(engine.saveError().contains(QStringLiteral("Acção inválida")));
    }

    void draftSavePersistsConfigurationAndWorkspaceIsolation() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
        const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
        QVERIFY2(first.has_value() && second.has_value(), qPrintable(error));

        AutomationEngine engine(&repository, nullptr, nullptr);
        const QString conditionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        QVariantMap draft =
            draftMap(QStringLiteral("Temporizada"), QStringLiteral("timer"), 120000, true);
        draft.insert(QStringLiteral("workspaceId"), second->id);
        draft.insert(QStringLiteral("triggerPath"),
                     QString(QDir::homePath() + QStringLiteral("/lc-draft-entrada.txt")));
        draft.insert(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("pasta")},
                                              {QStringLiteral("kind"), QStringLiteral("Path")},
                                              {QStringLiteral("value"), QDir::homePath()}}});
        draft.insert(QStringLiteral("conditions"),
                     QVariantList{QVariantMap{
                         {QStringLiteral("id"), conditionId},
                         {QStringLiteral("variableName"), QStringLiteral("lc.lastRunStatus")},
                         {QStringLiteral("op"), QStringLiteral("IsSet")},
                         {QStringLiteral("value"), QString()}}});
        draft.insert(QStringLiteral("grantedPermissions"), QStringList{QStringLiteral("launch")});

        AutomationAction encoded = action(QStringLiteral("launch"), QStringLiteral("app-draft"));
        encoded.conditions = {conditionId};
        encoded.requiredPermissions = {QStringLiteral("launch")};
        encoded.confirmBeforeRun = true;
        const QString id = engine.saveAutomationDraft(first->id, {}, draft, encode(encoded));
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));
        QVERIFY(repository.automations(second->id, &error).isEmpty());

        QList<Automation> stored = repository.automations(first->id, &error);
        QCOMPARE(stored.size(), 1);
        const Automation& saved = stored.constFirst();
        QCOMPARE(saved.triggerPath,
                 QString(QDir::homePath() + QStringLiteral("/lc-draft-entrada.txt")));
        QCOMPARE(saved.triggerIntervalMs, 120000);
        QVERIFY(saved.consentGiven);
        QCOMPARE(saved.consentRevisionAtGrant, static_cast<qint64>(saved.consentRevision));
        QCOMPARE(saved.permissionsVersion, 1);
        QCOMPARE(saved.grantedPermissions, (QStringList{QStringLiteral("launch")}));
        QCOMPARE(saved.variables.size(), 1);
        QCOMPARE(saved.conditions.first().id, conditionId);
        QCOMPARE(saved.actions.first().conditions, (QStringList{conditionId}));
        QCOMPARE(saved.actions.first().requiredPermissions,
                 (QStringList{QStringLiteral("launch")}));
        QVERIFY(saved.actions.first().confirmBeforeRun);

        const quint64 revision = saved.consentRevision;
        QVERIFY(!engine.saveAutomationDraft(first->id, id, draft, encode(encoded)).isEmpty());
        stored = repository.automations(first->id, &error);
        QCOMPARE(stored.constFirst().consentRevision, revision);

        QVariantMap changed = draft;
        changed.insert(QStringLiteral("trigger"), QStringLiteral("manual"));
        changed.insert(QStringLiteral("consentGiven"), false);
        QVERIFY(!engine.saveAutomationDraft(first->id, id, changed, encode(encoded)).isEmpty());
        stored = repository.automations(first->id, &error);
        QCOMPARE(stored.constFirst().consentRevision, revision + 1);
        QCOMPARE(stored.constFirst().consentRevisionAtGrant, -1);
        QVERIFY(!stored.constFirst().consentGiven);
    }

    void editorInvokablesAreExposedToQml() {
        EngineFixture fixture;
        fixture.engine.setCooldownMs(0);
        QString id;
        QVERIFY(QMetaObject::invokeMethod(&fixture.engine, "createId", Q_RETURN_ARG(QString, id)));
        QVERIFY(!QUuid::fromString(id).isNull());

        bool needsConsent = false;
        QVERIFY(QMetaObject::invokeMethod(&fixture.engine, "triggerRequiresConsent",
                                          Q_RETURN_ARG(bool, needsConsent),
                                          Q_ARG(QString, QStringLiteral("timer"))));
        QVERIFY(needsConsent);

        QVariantMap draft = draftMap(QStringLiteral("Rascunho"), QStringLiteral("manual"));
        const QStringList actions =
            encode(action(QStringLiteral("launch"), QStringLiteral("app-qml")));
        bool accepted = false;
        QVERIFY(QMetaObject::invokeMethod(&fixture.engine, "validateAutomationDraft",
                                          Q_RETURN_ARG(bool, accepted), Q_ARG(QVariantMap, draft),
                                          Q_ARG(QStringList, actions)));
        QVERIFY(accepted);

        const QString stableId = id;
        QString runId;
        QVERIFY(QMetaObject::invokeMethod(
            &fixture.engine, "runDraft", Q_RETURN_ARG(QString, runId),
            Q_ARG(QString, QStringLiteral("ws-qml")), Q_ARG(QString, QStringLiteral("Rascunho")),
            Q_ARG(QString, QStringLiteral("manual")), Q_ARG(QStringList, actions),
            Q_ARG(bool, false), Q_ARG(QString, stableId)));
        QVERIFY(!runId.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(fixture.engine.history().size(), 1, 3000);
        QCOMPARE(fixture.engine.history().constFirst().status, QStringLiteral("Completed"));

        // Rascunho explícito: nem a repetição nem o botão da interface são válidos.
        QString repeatedId;
        QVERIFY(QMetaObject::invokeMethod(
            &fixture.engine, "repeat", Q_RETURN_ARG(QString, repeatedId), Q_ARG(QString, runId)));
        QVERIFY(repeatedId.isEmpty());
        QVERIFY(!fixture.engine.saveError().isEmpty());
        const QVariantMap draftRow = fixture.engine.runHistory().constFirst().toMap();
        QVERIFY(draftRow.value(QStringLiteral("isDraft")).toBool());
        QVERIFY(!draftRow.value(QStringLiteral("repeatable")).toBool());

        // Um run de automatização gravada continua a ser repetível via invokable.
        const QString savedRun = fixture.engine.run(
            automation(QStringLiteral("manual"),
                       {action(QStringLiteral("launch"), QStringLiteral("app-qml"))}));
        QTRY_COMPARE_WITH_TIMEOUT(fixture.engine.history().size(), 2, 3000);
        const QVariantMap savedRow = fixture.engine.runHistory().constFirst().toMap();
        QVERIFY(!savedRow.value(QStringLiteral("isDraft")).toBool());
        QVERIFY(savedRow.value(QStringLiteral("repeatable")).toBool());
        QVERIFY(QMetaObject::invokeMethod(&fixture.engine, "repeat",
                                          Q_RETURN_ARG(QString, repeatedId),
                                          Q_ARG(QString, savedRun)));
        QVERIFY(!repeatedId.isEmpty());
        QVERIFY(QMetaObject::invokeMethod(&fixture.engine, "repeat",
                                          Q_RETURN_ARG(QString, repeatedId),
                                          Q_ARG(QString, QStringLiteral("inexistente"))));
        QVERIFY(repeatedId.isEmpty());
        QVERIFY(!fixture.engine.saveError().isEmpty());
    }

    void configChangeForcesNewConsent() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace =
            repository.create(QStringLiteral("Consentimento"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        AutomationEngine engine(&repository, nullptr, nullptr);
        QVariantMap draft =
            draftMap(QStringLiteral("Temporizada"), QStringLiteral("timer"), 120000, true);
        draft.insert(QStringLiteral("triggerPath"),
                     QString(QDir::homePath() + QStringLiteral("/lc-consentimento.txt")));
        const QStringList actions = encode(action(QStringLiteral("delay"), {}, 10));
        const QString id = engine.saveAutomationDraft(workspace->id, {}, draft, actions);
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));
        QVERIFY(engine.consentValid(workspace->id, id));

        // Mesmo com consentimento no mapa, alterar configuração revoga o consentimento.
        QVariantMap changed = draft;
        changed.insert(QStringLiteral("triggerIntervalMs"), 180000);
        QVERIFY(!engine.saveAutomationDraft(workspace->id, id, changed, actions).isEmpty());
        QList<Automation> stored = repository.automations(workspace->id, &error);
        QCOMPARE(stored.constFirst().consentRevisionAtGrant, -1);
        QVERIFY(!stored.constFirst().consentGiven);
        QVERIFY(!engine.consentValid(workspace->id, id));

        // Um segundo guardar, sem alterar configuração, é o acto explícito de consentimento.
        QVERIFY(!engine.saveAutomationDraft(workspace->id, id, changed, actions).isEmpty());
        stored = repository.automations(workspace->id, &error);
        QVERIFY(stored.constFirst().consentGiven);
        QCOMPARE(stored.constFirst().consentRevisionAtGrant,
                 static_cast<qint64>(stored.constFirst().consentRevision));
        QVERIFY(engine.consentValid(workspace->id, id));
        QVERIFY(!engine.consentValid(workspace->id, QStringLiteral("desconhecida")));
    }

    void conditionIdsAreValidatedAndRoundTrip() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Condições"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));

        AutomationEngine engine(&repository, nullptr, nullptr);
        QVariantMap draft = draftMap(QStringLiteral("Duas condições"), QStringLiteral("manual"));
        draft.insert(
            QStringLiteral("conditions"),
            QVariantList{QVariantMap{{QStringLiteral("id"), QStringLiteral("c-1")},
                                     {QStringLiteral("variableName"), QStringLiteral("alvo")},
                                     {QStringLiteral("op"), QStringLiteral("IsSet")},
                                     {QStringLiteral("value"), QString()}},
                         QVariantMap{{QStringLiteral("id"), QStringLiteral("c-2")},
                                     {QStringLiteral("variableName"), QStringLiteral("alvo")},
                                     {QStringLiteral("op"), QStringLiteral("IsUnset")},
                                     {QStringLiteral("value"), QString()}}});
        draft.insert(QStringLiteral("variables"),
                     QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("alvo")},
                                              {QStringLiteral("kind"), QStringLiteral("Text")},
                                              {QStringLiteral("value"), QStringLiteral("abc")}}});
        AutomationAction encoded = action(QStringLiteral("launch"), QStringLiteral("app-cond"));
        encoded.conditions = {QStringLiteral("c-1"), QStringLiteral("c-2")};
        const QStringList actions = encode(encoded);
        QVERIFY2(engine.validateAutomationDraft(draft, actions), qPrintable(engine.saveError()));

        const QString id = engine.saveAutomationDraft(workspace->id, {}, draft, actions);
        QVERIFY2(!id.isEmpty(), qPrintable(engine.saveError()));
        const QVariantMap saved = engine.savedAutomations(workspace->id).constFirst().toMap();
        QCOMPARE(saved.value(QStringLiteral("conditions")).toList().size(), 2);
        QCOMPARE(saved.value(QStringLiteral("actions"))
                     .toList()
                     .constFirst()
                     .toMap()
                     .value(QStringLiteral("conditions"))
                     .toStringList()
                     .join(u','),
                 (QStringLiteral("c-1,c-2")));

        // round-trip: o editor volta a enviar exactamente o que leu.
        QVERIFY(!engine.saveAutomationDraft(workspace->id, id, draft, actions).isEmpty());
        QCOMPARE(
            repository.automations(workspace->id, &error).constFirst().actions.first().conditions,
            (QStringList{QStringLiteral("c-1"), QStringLiteral("c-2")}));

        AutomationAction broken = encoded;
        broken.conditions = {QStringLiteral("c-1"), QStringLiteral("c-3")};
        QVERIFY(!engine.validateAutomationDraft(draft, encode(broken)));
        QVERIFY(engine.saveError().contains(QStringLiteral("c-3")));
        QVERIFY(engine.saveAutomationDraft(workspace->id, id, draft, encode(broken)).isEmpty());
        QCOMPARE(
            repository.automations(workspace->id, &error).constFirst().actions.first().conditions,
            (QStringList{QStringLiteral("c-1"), QStringLiteral("c-2")}));
    }

    void draftRepeatIsRefusedInProduction() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("engine.sqlite3")));
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        AutomationRepository history(&database);
        QVERIFY2(history.initialize(&error), qPrintable(error));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto workspace = repository.create(QStringLiteral("Produção"), QString(), &error);
        QVERIFY2(workspace.has_value(), qPrintable(error));
        FakeLauncher launcher;
        AutomationEngine engine(&repository, &launcher, &history);
        engine.setCooldownMs(0);
        QSignalSpy finished(&engine, &AutomationEngine::runFinished);

        const QString draftId = engine.runDraft(
            workspace->id, QStringLiteral("Rascunho"), QStringLiteral("manual"),
            encode(action(QStringLiteral("launch"), QStringLiteral("app-draft-run"))), false,
            QStringLiteral("draft-production"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(engine.repeat(draftId), QString());
        QVERIFY(engine.saveError().contains(QStringLiteral("rascunho")));
        const QVariantMap draftRow = engine.runHistory().constFirst().toMap();
        QVERIFY(draftRow.value(QStringLiteral("isDraft")).toBool());
        QVERIFY(!draftRow.value(QStringLiteral("repeatable")).toBool());

        const QString savedId = engine.saveAutomation(
            workspace->id, {}, QStringLiteral("Gravada"), QStringLiteral("manual"),
            encode(action(QStringLiteral("launch"), QStringLiteral("app-saved-run"))));
        QVERIFY2(!savedId.isEmpty(), qPrintable(engine.saveError()));
        const QString runId = engine.runSaved(workspace->id, savedId, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        const QVariantMap savedRow = engine.runHistory().constFirst().toMap();
        QVERIFY(!savedRow.value(QStringLiteral("isDraft")).toBool());
        QVERIFY(savedRow.value(QStringLiteral("repeatable")).toBool());
        const QString repeated = engine.repeat(runId);
        QVERIFY2(!repeated.isEmpty(), qPrintable(engine.saveError()));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 3000);
        QCOMPARE(launcher.targets,
                 (QStringList{QStringLiteral("app-draft-run"), QStringLiteral("app-saved-run"),
                              QStringLiteral("app-saved-run")}));
    }
};

QTEST_MAIN(AutomationEngineTest)

#include "tst_automation_engine.moc"
