#include "application/activation_service.h"
#include "application/automation_engine.h"
#include "application/automation_trigger_dispatcher.h"
#include "application/global_shortcut_manager.h"
#include "application/instance_controller.h"
#include "infrastructure/automation_repository.h"
#include "infrastructure/database.h"
#include "infrastructure/desktop_environment.h"
#include "infrastructure/hyprland/hyprland_backend.h"
#include "infrastructure/kwin/kwin_window_backend.h"
#include "infrastructure/plugin_registry.h"
#include "infrastructure/process_launcher.h"
#include "infrastructure/settings.h"
#include "infrastructure/sway/sway_backend.h"
#include "infrastructure/workspace_repository.h"
#include "presentation/settings_model.h"
#include "presentation/workspace_list_model.h"

#include <KIconTheme>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QAbstractItemModel>
#include <QApplication>
#include <QDir>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <memory>

int main(int argc, char* argv[]) {
    KIconTheme::initTheme();

    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Linux Context"));
    QApplication::setOrganizationDomain(QStringLiteral("linuxcontext.org"));
    QApplication::setApplicationName(QStringLiteral("Linux Context"));
    QApplication::setDesktopFileName(QStringLiteral("org.linuxcontext.LinuxContext"));
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("linux-context"));

    QApplication::setStyle(QStringLiteral("breeze"));
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }

    // Guard before any backend initialization: the second instance raises the first
    // and exits without registering org.linuxcontext.Agent.
    InstanceController instanceController(QStringLiteral("org.linuxcontext.App"), &app);
    if (!instanceController.tryAcquire()) {
        instanceController.requestRaise();
        return 0;
    }

    const QString dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString databasePath =
        QDir(dataDirectory).filePath(QStringLiteral("linux-context.sqlite3"));

    WorkspaceRepository repository(databasePath);
    QString initializationError;
    if (!repository.initialize(&initializationError)) {
        qCritical().noquote() << "Failed to initialize the database:" << initializationError;
        return 1;
    }

    WorkspaceListModel workspaceModel(&repository);

    GlobalShortcutManager globalShortcuts;
    const auto syncGlobalShortcuts = [&repository, &globalShortcuts] {
        QString error;
        const QList<Workspace> workspaces = repository.listAll(false, &error);
        QStringList ids;
        for (const Workspace& workspace : workspaces) {
            globalShortcuts.setWorkspaceName(workspace.id, workspace.name);
            ids.append(workspace.id);
        }
        globalShortcuts.sync(ids);
    };
    syncGlobalShortcuts();
    QObject::connect(&workspaceModel, &QAbstractItemModel::modelReset, &app, syncGlobalShortcuts);

    ProcessLauncher launcher;
    const Compositor detectedCompositor = DesktopEnvironment::detect();
    std::unique_ptr<WindowManagerBackend> windowBackend;
    KWinWindowBackend* kwinBackend = nullptr;
    if (detectedCompositor == Compositor::PlasmaWayland) {
        auto kwin = std::make_unique<KWinWindowBackend>();
        kwinBackend = kwin.get();
        windowBackend = std::move(kwin);
    } else if (detectedCompositor == Compositor::Sway) {
        windowBackend = std::make_unique<SwayBackend>();
    } else if (detectedCompositor == Compositor::Hyprland) {
        // A1: conservative instantiation - detection/init/fake IPC never promote capabilities
        // announced; CompositorBackends keeps Hyprland empty until real evidence exists.
        windowBackend = std::make_unique<HyprlandBackend>();
    }
    if (kwinBackend != nullptr) {
        QObject::connect(&app, &QCoreApplication::aboutToQuit, kwinBackend,
                         [kwinBackend] { kwinBackend->shutdown(); });
    }
    ActivationService activationService(&repository, &launcher, windowBackend.get());
    activationService.setCompositor(detectedCompositor);
    activationService.refreshBackendStatus();

    const KSharedConfigPtr preferencesConfig =
        KSharedConfig::openConfig(QStringLiteral("linuxcontextrc"));
    Settings settings(preferencesConfig.data());
    SettingsModel settingsModel(&settings, &globalShortcuts);
    QApplication::setPalette(settingsModel.applicationPalette());
    QObject::connect(&settings, &Settings::changed, &app, [&settingsModel] {
        QApplication::setPalette(settingsModel.applicationPalette());
    });

    // Metadata only: no plugin code is loaded at this stage.
    const KSharedConfigPtr pluginConfig =
        KSharedConfig::openConfig(QStringLiteral("linuxcontext-pluginsrc"));
    PluginRegistry pluginRegistry(pluginConfig.data());
    pluginRegistry.discover();

    Database historyDatabase(databasePath);
    if (!historyDatabase.initialize(&initializationError)) {
        qCritical().noquote() << "Failed to initialize history:" << initializationError;
        return 1;
    }
    AutomationRepository historyRepository(&historyDatabase);
    if (!historyRepository.initialize(&initializationError)) {
        qCritical().noquote() << "Failed to initialize history:" << initializationError;
        return 1;
    }
    AutomationEngine automationEngine(&repository, &launcher, &historyRepository);
    automationEngine.setConfirmationCallback(
        [&settingsModel](const QString&) { return settingsModel.confirmBeforeActivate(); });

    AutomationTriggerDispatcher triggerDispatcher(&repository, &automationEngine);
    triggerDispatcher.registerTriggers(true); // startup: fire SessionStart once

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.rootContext()->setContextProperty(QStringLiteral("instanceController"),
                                             &instanceController);
    engine.rootContext()->setContextProperty(QStringLiteral("workspaceModel"), &workspaceModel);
    engine.rootContext()->setContextProperty(QStringLiteral("activationService"),
                                             &activationService);
    engine.rootContext()->setContextProperty(QStringLiteral("settingsModel"), &settingsModel);
    engine.rootContext()->setContextProperty(QStringLiteral("globalShortcuts"), &globalShortcuts);
    engine.rootContext()->setContextProperty(QStringLiteral("automationEngine"), &automationEngine);
    engine.rootContext()->setContextProperty(QStringLiteral("automationTriggers"),
                                             &triggerDispatcher);
    engine.rootContext()->setContextProperty(QStringLiteral("pluginRegistry"), &pluginRegistry);
    engine.loadFromModule(QStringLiteral("org.linuxcontext.app"), QStringLiteral("Main"));

    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Could not load the QML interface.";
        return 1;
    }

    const int exitCode = QApplication::exec();

    triggerDispatcher.shutdown();
    if (kwinBackend != nullptr) {
        kwinBackend->shutdown();
    }
    return exitCode;
}
