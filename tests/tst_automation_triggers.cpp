#include "application/automation_engine.h"
#include "application/automation_trigger_dispatcher.h"
#include "domain/automation.h"
#include "domain/automation_action.h"
#include "domain/ports/application_launcher.h"
#include "infrastructure/automation_repository.h"
#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUuid>
#include <QVariantMap>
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

Automation makeAutomation(const QString& id, const QString& workspaceId, const QString& trigger,
                          const QString& target) {
    Automation automation;
    automation.id = id;
    automation.workspaceId = workspaceId;
    automation.name = QStringLiteral("Automatização de teste");
    automation.trigger = trigger;
    automation.enabled = true;
    AutomationAction action;
    action.type = QStringLiteral("launch");
    action.target = target;
    automation.actions = {action};
    automation.consentGiven = true;
    automation.consentRevision = 1;
    automation.consentRevisionAtGrant = 1;
    return automation;
}

struct Fixture final {
    Fixture()
        : database(directory.filePath(QStringLiteral("triggers.sqlite3"))), history(&database),
          repository(&database), engine(&repository, &launcher, &history),
          dispatcher(&repository, &engine) {
        valid = database.initialize(&error) && history.initialize(&error) &&
                repository.initialize(&error);
        if (!valid) {
            return;
        }
        const auto workspace = repository.create(QStringLiteral("Principal"), QString(), &error);
        if (workspace.has_value()) {
            workspaceId = workspace->id;
        }
        valid = !workspaceId.isEmpty();
    }

    QTemporaryDir directory;
    Database database;
    AutomationRepository history;
    WorkspaceRepository repository;
    FakeLauncher launcher;
    AutomationEngine engine;
    AutomationTriggerDispatcher dispatcher;
    QString workspaceId;
    QString error;
    bool valid = false;
};

QString statusFor(const AutomationTriggerDispatcher& dispatcher, const QString& id) {
    for (const QVariant& item : dispatcher.registeredTriggers()) {
        const QVariantMap entry = item.toMap();
        if (entry.value(QStringLiteral("id")).toString() == id) {
            return entry.value(QStringLiteral("status")).toString();
        }
    }
    return {};
}

QString workspaceFor(const AutomationTriggerDispatcher& dispatcher, const QString& id) {
    for (const QVariant& item : dispatcher.registeredTriggers()) {
        const QVariantMap entry = item.toMap();
        if (entry.value(QStringLiteral("id")).toString() == id) {
            return entry.value(QStringLiteral("workspaceId")).toString();
        }
    }
    return {};
}

void touch(const QString& path) {
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write("dados");
    }
}

void revokeConsent(Fixture& fixture, const QString& id) {
    QString error;
    QList<Automation> stored = fixture.repository.automations(fixture.workspaceId, &error);
    for (Automation& candidate : stored) {
        if (candidate.id == id) {
            ++candidate.consentRevision;
            candidate.consentRevisionAtGrant = -1;
            QVERIFY2(fixture.repository.saveAutomation(candidate, &error), qPrintable(error));
            return;
        }
    }
    QFAIL("Automatização não encontrada para revogar consentimento.");
}

QTimer* timerFor(AutomationTriggerDispatcher& dispatcher, const QString& id) {
    for (QTimer* timer : dispatcher.findChildren<QTimer*>()) {
        if (timer->objectName() == id) {
            return timer;
        }
    }
    return nullptr;
}

} // namespace

class AutomationTriggersTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void initTestCase() {
        qRegisterMetaType<AutomationRun>();
    }

    void sessionStartFiresOnlyWithEnabledConsentInEveryWorkspace() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        const auto other =
            fixture.repository.create(QStringLiteral("Secundário"), QString(), &fixture.error);
        QVERIFY2(other.has_value(), qPrintable(fixture.error));

        Automation allowed =
            makeAutomation(QStringLiteral("start-ok"), fixture.workspaceId,
                           QStringLiteral("sessionStart"), QStringLiteral("app-start"));
        QVERIFY2(fixture.repository.saveAutomation(allowed, &fixture.error),
                 qPrintable(fixture.error));
        Automation elsewhere =
            makeAutomation(QStringLiteral("start-other"), other->id,
                           QStringLiteral("session_start"), QStringLiteral("app-other"));
        QVERIFY2(fixture.repository.saveAutomation(elsewhere, &fixture.error),
                 qPrintable(fixture.error));

        Automation disabled = allowed;
        disabled.id = QStringLiteral("start-disabled");
        disabled.enabled = false;
        QVERIFY2(fixture.repository.saveAutomation(disabled, &fixture.error),
                 qPrintable(fixture.error));
        Automation noConsent = allowed;
        noConsent.id = QStringLiteral("start-no-consent");
        noConsent.consentGiven = false;
        QVERIFY2(fixture.repository.saveAutomation(noConsent, &fixture.error),
                 qPrintable(fixture.error));
        Automation stale = allowed;
        stale.id = QStringLiteral("start-stale");
        stale.consentRevisionAtGrant = -1;
        QVERIFY2(fixture.repository.saveAutomation(stale, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QCOMPARE(workspaceFor(fixture.dispatcher, allowed.id), fixture.workspaceId);
        QCOMPARE(workspaceFor(fixture.dispatcher, elsewhere.id), other->id);
        QVERIFY(statusFor(fixture.dispatcher, disabled.id).isEmpty());
        QVERIFY(statusFor(fixture.dispatcher, noConsent.id).isEmpty());
        QVERIFY(statusFor(fixture.dispatcher, stale.id).isEmpty());
        QCOMPARE(fixture.launcher.targets.size(), 2);
        QVERIFY(fixture.launcher.targets.contains(QStringLiteral("app-start")));
        QVERIFY(fixture.launcher.targets.contains(QStringLiteral("app-other")));
    }

    void savingRebuildsTriggersWithoutRefiringSessionStart() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        fixture.engine.setCooldownMs(0);
        const auto other =
            fixture.repository.create(QStringLiteral("Outro"), QString(), &fixture.error);
        QVERIFY2(other.has_value(), qPrintable(fixture.error));

        Automation first =
            makeAutomation(QStringLiteral("save-start-a"), fixture.workspaceId,
                           QStringLiteral("sessionStart"), QStringLiteral("app-save-a"));
        Automation second =
            makeAutomation(QStringLiteral("save-start-b"), other->id,
                           QStringLiteral("session_start"), QStringLiteral("app-save-b"));
        QVERIFY2(fixture.repository.saveAutomation(first, &fixture.error),
                 qPrintable(fixture.error));
        QVERIFY2(fixture.repository.saveAutomation(second, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);

        // O editor chama registerTriggers(false) depois de gravar: observadores novos, sem disparo.
        fixture.dispatcher.registerTriggers(false);
        QTest::qWait(200);
        QCOMPARE(finished.count(), 2);
        QCOMPARE(fixture.launcher.targets,
                 (QStringList{QStringLiteral("app-save-a"), QStringLiteral("app-save-b")}));

        // O arranque da aplicação continua a disparar uma vez por automatização consentida.
        fixture.dispatcher.registerTriggers(true);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 4, 3000);
        QCOMPARE(fixture.launcher.targets.size(), 4);
    }

    void fileAppearedWatchesParentAndFiresOnce() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir watched(QDir::homePath() + QStringLiteral("/lc-trigger-XXXXXX"));
        QVERIFY(watched.isValid());

        Automation automation =
            makeAutomation(QStringLiteral("file-once"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-file"));
        automation.triggerPath = watched.path() + QStringLiteral("/novo.txt");
        QVERIFY2(fixture.repository.saveAutomation(automation, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, automation.id), QStringLiteral("active"));

        touch(automation.triggerPath);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));

        // Um segundo evento para o mesmo ficheiro não deve gerar outra execução.
        QFileSystemWatcher* watcher = nullptr;
        for (QFileSystemWatcher* candidate :
             fixture.dispatcher.findChildren<QFileSystemWatcher*>()) {
            watcher = candidate;
        }
        QVERIFY(watcher != nullptr);
        QVERIFY(
            QMetaObject::invokeMethod(watcher, "directoryChanged", Q_ARG(QString, watched.path())));
        QTest::qWait(100);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(fixture.launcher.targets, (QStringList{QStringLiteral("app-file")}));
    }

    void missingParentReportsUnavailableWithoutWatcher() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        Automation automation =
            makeAutomation(QStringLiteral("file-missing"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-missing"));
        automation.triggerPath = QDir::homePath() + QStringLiteral("/lc-inexistente-") +
                                 QUuid::createUuid().toString(QUuid::WithoutBraces) +
                                 QStringLiteral("/entrada.txt");
        QVERIFY2(!QDir(QFileInfo(automation.triggerPath).absolutePath()).exists(),
                 "A pasta de teste já existe.");
        QVERIFY2(fixture.repository.saveAutomation(automation, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, automation.id),
                 QStringLiteral("trigger path unavailable"));
        QVERIFY(fixture.dispatcher.findChildren<QFileSystemWatcher*>().isEmpty());
        QTest::qWait(100);
        QCOMPARE(finished.count(), 0);
    }

    void consentRevocationBlocksAutomaticTriggers() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir watched(QDir::homePath() + QStringLiteral("/lc-trigger-XXXXXX"));
        QVERIFY(watched.isValid());

        Automation file =
            makeAutomation(QStringLiteral("file-revoked"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-revoked"));
        file.triggerPath = watched.path() + QStringLiteral("/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(file, &fixture.error),
                 qPrintable(fixture.error));
        Automation timerAutomation =
            makeAutomation(QStringLiteral("timer-revoked"), fixture.workspaceId,
                           QStringLiteral("timer"), QStringLiteral("app-timer-revoked"));
        timerAutomation.triggerIntervalMs = kMinAutomationIntervalMs;
        QVERIFY2(fixture.repository.saveAutomation(timerAutomation, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, file.id), QStringLiteral("active"));
        revokeConsent(fixture, file.id);
        revokeConsent(fixture, timerAutomation.id);

        QTimer* timer = timerFor(fixture.dispatcher, timerAutomation.id);
        QVERIFY(timer != nullptr);
        timer->stop();
        timer->setSingleShot(true);
        timer->setInterval(10);
        timer->start();
        touch(file.triggerPath);

        // A revogação é detectada antes de sequer submeter a execução ao motor.
        QTest::qWait(200);
        QCOMPARE(finished.count(), 0);
        QVERIFY(fixture.launcher.targets.isEmpty());
    }

    void synchronousConsentChecksStayCheap() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));

        Automation automation =
            makeAutomation(QStringLiteral("consent-cost"), fixture.workspaceId,
                           QStringLiteral("manual"), QStringLiteral("app-consent-cost"));
        QVERIFY2(fixture.repository.saveAutomation(automation, &fixture.error),
                 qPrintable(fixture.error));

        // Mede o trabalho síncrono feito na thread da interface sem expor allowedNow() (privado):
        // consentValid() e a leitura automations() ao SQLite que o dispatcher executa.
        constexpr int iterations = 50;
        QElapsedTimer timer;
        timer.start();
        bool ok = true;
        for (int i = 0; i < iterations; ++i) {
            const bool consent = fixture.engine.consentValid(fixture.workspaceId, automation.id);
            QString error;
            const QList<Automation> stored =
                fixture.repository.automations(fixture.workspaceId, &error);
            const bool iterationOk = consent && error.isEmpty() && !stored.isEmpty();
            ok = ok && iterationOk;
        }
        const qint64 nanos = timer.nsecsElapsed();
        const qint64 elapsedMs = nanos / 1'000'000;
        const double averageMs = static_cast<double>(nanos) / 1'000'000.0 / (2 * iterations);
        qDebug() << "consent lookup:" << elapsedMs << "ms total," << averageMs << "ms/leitura ("
                 << iterations << "consentValid +" << iterations << "automations)";
        QVERIFY(ok);
        QVERIFY2(elapsedMs < 100, qPrintable(QString::number(elapsedMs)));
    }

    void timerOutOfRangeIsFlaggedAndValidFires() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        Automation timerAutomation =
            makeAutomation(QStringLiteral("timer-ok"), fixture.workspaceId, QStringLiteral("timer"),
                           QStringLiteral("app-timer"));
        timerAutomation.triggerIntervalMs = kMinAutomationIntervalMs;
        QVERIFY2(fixture.repository.saveAutomation(timerAutomation, &fixture.error),
                 qPrintable(fixture.error));
        Automation shortTimer =
            makeAutomation(QStringLiteral("timer-short"), fixture.workspaceId,
                           QStringLiteral("timer"), QStringLiteral("app-short"));
        shortTimer.triggerIntervalMs = kMinAutomationIntervalMs / 2;
        QVERIFY2(fixture.repository.saveAutomation(shortTimer, &fixture.error),
                 qPrintable(fixture.error));
        Automation longTimer = makeAutomation(QStringLiteral("timer-long"), fixture.workspaceId,
                                              QStringLiteral("timer"), QStringLiteral("app-long"));
        longTimer.triggerIntervalMs = kMaxAutomationIntervalMs * 2;
        QVERIFY2(fixture.repository.saveAutomation(longTimer, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, shortTimer.id),
                 QStringLiteral("trigger interval invalid"));
        QCOMPARE(statusFor(fixture.dispatcher, longTimer.id),
                 QStringLiteral("trigger interval invalid"));
        QCOMPARE(statusFor(fixture.dispatcher, timerAutomation.id), QStringLiteral("active"));
        QVERIFY(timerFor(fixture.dispatcher, shortTimer.id) == nullptr);
        QVERIFY(timerFor(fixture.dispatcher, longTimer.id) == nullptr);
        QTimer* validTimer = timerFor(fixture.dispatcher, timerAutomation.id);
        QVERIFY(validTimer != nullptr);
        QCOMPARE(validTimer->interval(), kMinAutomationIntervalMs);

        // Acelera apenas o QTimer real para não esperar 60 s no teste.
        validTimer->stop();
        validTimer->setSingleShot(true);
        validTimer->setInterval(10);
        validTimer->start();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(finished.at(0).at(0).value<AutomationRun>().status, QStringLiteral("Completed"));
        QCOMPARE(fixture.launcher.targets, (QStringList{QStringLiteral("app-timer")}));
    }

    void pathSubstitutionIsRevalidated() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir watched(QDir::homePath() + QStringLiteral("/lc-trigger-XXXXXX"));
        QVERIFY(watched.isValid());

        Automation valid =
            makeAutomation(QStringLiteral("file-substituted"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-substituted"));
        AutomationVariable folder;
        folder.name = QStringLiteral("pasta");
        folder.kind = AutomationVariableKind::Path;
        folder.value = watched.path();
        valid.variables = {folder};
        valid.triggerPath = QStringLiteral("${pasta}/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(valid, &fixture.error),
                 qPrintable(fixture.error));

        Automation outside =
            makeAutomation(QStringLiteral("file-outside"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-outside"));
        AutomationVariable foreign;
        foreign.name = QStringLiteral("fora");
        foreign.kind = AutomationVariableKind::Text;
        foreign.value = QStringLiteral("/tmp");
        outside.variables = {foreign};
        outside.triggerPath = QStringLiteral("${fora}/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(outside, &fixture.error),
                 qPrintable(fixture.error));

        Automation undefined =
            makeAutomation(QStringLiteral("file-undefined"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-undefined"));
        undefined.triggerPath = QStringLiteral("${desconhecida}/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(undefined, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, valid.id), QStringLiteral("active"));
        QCOMPARE(statusFor(fixture.dispatcher, outside.id), QStringLiteral("trigger path invalid"));
        QCOMPARE(statusFor(fixture.dispatcher, undefined.id),
                 QStringLiteral("trigger path invalid"));
        QCOMPARE(fixture.dispatcher.findChildren<QFileSystemWatcher*>().size(), 1);

        touch(watched.path() + QStringLiteral("/entrada.txt"));
        touch(QStringLiteral("/tmp/entrada.txt"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
        QCOMPARE(fixture.launcher.targets, (QStringList{QStringLiteral("app-substituted")}));
        QFile::remove(QStringLiteral("/tmp/entrada.txt"));
    }

    void fileTriggerRejectsParentSymlinkSwap() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir outside(QStringLiteral("/tmp/lc-outside-XXXXXX"));
        QVERIFY(outside.isValid());
        QTemporaryDir watched(QDir::homePath() + QStringLiteral("/lc-trigger-XXXXXX"));
        QVERIFY(watched.isValid());

        Automation automation =
            makeAutomation(QStringLiteral("file-swap"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-file-swap"));
        automation.triggerPath = watched.path() + QStringLiteral("/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(automation, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, automation.id), QStringLiteral("active"));

        // A pasta vigiada passa a symlink para fora das raízes permitidas.
        const QString moved = watched.path() + QStringLiteral("-antiga");
        QVERIFY2(QDir().rename(watched.path(), moved), "Não foi possível mover a pasta vigiada.");
        QVERIFY2(QFile::link(outside.path(), watched.path()), "Não foi possível criar o symlink.");
        touch(automation.triggerPath);

        QFileSystemWatcher* watcher = nullptr;
        for (QFileSystemWatcher* candidate :
             fixture.dispatcher.findChildren<QFileSystemWatcher*>()) {
            watcher = candidate;
        }
        QVERIFY(watcher != nullptr);
        // O inotify vigiava o inode antigo: reproduz o evento na nova pasta manualmente.
        QVERIFY(
            QMetaObject::invokeMethod(watcher, "directoryChanged", Q_ARG(QString, watched.path())));
        QTest::qWait(200);

        const int runs = finished.count();
        const QString status = statusFor(fixture.dispatcher, automation.id);

        // Restaura a pasta real antes de o QTemporaryDir apagar o alvo do symlink.
        QFile::remove(automation.triggerPath);
        QFile::remove(watched.path());
        QDir().rename(moved, watched.path());

        QCOMPARE(runs, 0);
        QVERIFY(fixture.launcher.targets.isEmpty());
        QVERIFY2(status == QStringLiteral("trigger path invalid") ||
                     status == QStringLiteral("trigger path unavailable"),
                 qPrintable(status));
    }

    void timerRebuildReplacesOldTimers() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        fixture.engine.setCooldownMs(0);

        // O dispatcher exige o mínimo de 60 s: acelera os QTimer reais como noutros testes.
        Automation automation =
            makeAutomation(QStringLiteral("timer-rebuild"), fixture.workspaceId,
                           QStringLiteral("timer"), QStringLiteral("app-timer-rebuild"));
        automation.triggerIntervalMs = kMinAutomationIntervalMs;
        QVERIFY2(fixture.repository.saveAutomation(automation, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QTimer* initial = timerFor(fixture.dispatcher, automation.id);
        QVERIFY(initial != nullptr);
        QCOMPARE(initial->interval(), kMinAutomationIntervalMs);
        initial->setInterval(100);

        const int changedInterval = kMinAutomationIntervalMs + 1000;
        QString error;
        const QList<Automation> stored =
            fixture.repository.automations(fixture.workspaceId, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        bool updated = false;
        for (const Automation& candidate : stored) {
            if (candidate.id == automation.id) {
                Automation changed = candidate;
                changed.triggerIntervalMs = changedInterval;
                QVERIFY2(fixture.repository.saveAutomation(changed, &error), qPrintable(error));
                updated = true;
            }
        }
        QVERIFY(updated);
        const int before = finished.count();
        fixture.dispatcher.registerTriggers(false);

        int rebuilt = 0;
        QTimer* newest = nullptr;
        for (QTimer* timer : fixture.dispatcher.findChildren<QTimer*>()) {
            if (timer->objectName() == automation.id) {
                ++rebuilt;
                QCOMPARE(timer->interval(), changedInterval);
                newest = timer;
            }
        }
        QCOMPARE(rebuilt, 1);
        QVERIFY(newest != nullptr);
        newest->setInterval(200);

        // Janela de 700 ms: tolera o agendamento do CI sem confundir um timer novo (200 ms)
        // com a acumulação do antigo (100 ms).
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > before, 700);
        QTest::qWait(250);
        QVERIFY2(finished.count() - before <= 2,
                 qPrintable(QString::number(finished.count() - before)));
    }

    void shutdownStopsWatchersAndTimers() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir watched(QDir::homePath() + QStringLiteral("/lc-trigger-XXXXXX"));
        QVERIFY(watched.isValid());

        Automation file =
            makeAutomation(QStringLiteral("file-stop"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-stop"));
        file.triggerPath = watched.path() + QStringLiteral("/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(file, &fixture.error),
                 qPrintable(fixture.error));
        Automation timerAutomation =
            makeAutomation(QStringLiteral("timer-stop"), fixture.workspaceId,
                           QStringLiteral("timer"), QStringLiteral("app-timer-stop"));
        timerAutomation.triggerIntervalMs = kMinAutomationIntervalMs;
        QVERIFY2(fixture.repository.saveAutomation(timerAutomation, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QVERIFY(!fixture.dispatcher.findChildren<QFileSystemWatcher*>().isEmpty());
        QVERIFY(!fixture.dispatcher.findChildren<QTimer*>().isEmpty());
        fixture.dispatcher.shutdown();

        QVERIFY(fixture.dispatcher.findChildren<QFileSystemWatcher*>().isEmpty());
        QVERIFY(fixture.dispatcher.findChildren<QTimer*>().isEmpty());
        QVERIFY(fixture.dispatcher.registeredTriggers().isEmpty());
        touch(file.triggerPath);
        QTest::qWait(100);
        QCOMPARE(finished.count(), 0);
    }

    void samePathFiresForEachAutomation() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir watched(QDir::homePath() + QStringLiteral("/lc-trigger-XXXXXX"));
        QVERIFY(watched.isValid());

        Automation first =
            makeAutomation(QStringLiteral("file-shared-a"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-shared-a"));
        first.triggerPath = watched.path() + QStringLiteral("/entrada.txt");
        Automation second = first;
        second.id = QStringLiteral("file-shared-b");
        second.actions.first().target = QStringLiteral("app-shared-b");
        QVERIFY2(fixture.repository.saveAutomation(first, &fixture.error),
                 qPrintable(fixture.error));
        QVERIFY2(fixture.repository.saveAutomation(second, &fixture.error),
                 qPrintable(fixture.error));

        QSignalSpy finished(&fixture.engine, &AutomationEngine::runFinished);
        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, first.id), QStringLiteral("active"));
        QCOMPARE(statusFor(fixture.dispatcher, second.id), QStringLiteral("active"));

        touch(first.triggerPath);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3000);
        QVERIFY(fixture.launcher.targets.contains(QStringLiteral("app-shared-a")));
        QVERIFY(fixture.launcher.targets.contains(QStringLiteral("app-shared-b")));
    }

    void symlinkOutsideAllowedRootIsRejected() {
        Fixture fixture;
        QVERIFY2(fixture.valid, qPrintable(fixture.error));
        QTemporaryDir outside(QStringLiteral("/tmp/lc-outside-XXXXXX"));
        QVERIFY(outside.isValid());
        QTemporaryDir linkDirectory(QDir::homePath() + QStringLiteral("/lc-link-XXXXXX"));
        QVERIFY(linkDirectory.isValid());
        const QString linkPath = linkDirectory.path() + QStringLiteral("/atalho");
        QVERIFY2(QFile::link(outside.path(), linkPath), qPrintable(linkDirectory.errorString()));

        Automation automation =
            makeAutomation(QStringLiteral("file-symlink"), fixture.workspaceId,
                           QStringLiteral("fileAppeared"), QStringLiteral("app-symlink"));
        automation.triggerPath = linkPath + QStringLiteral("/entrada.txt");
        QVERIFY2(fixture.repository.saveAutomation(automation, &fixture.error),
                 qPrintable(fixture.error));

        fixture.dispatcher.registerTriggers();
        QCOMPARE(statusFor(fixture.dispatcher, automation.id),
                 QStringLiteral("trigger path invalid"));
        QVERIFY(fixture.dispatcher.findChildren<QFileSystemWatcher*>().isEmpty());
    }
};

QTEST_MAIN(AutomationTriggersTest)

#include "tst_automation_triggers.moc"
