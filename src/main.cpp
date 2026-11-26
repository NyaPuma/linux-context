#include "application/activation_service.h"
#include "infrastructure/kwin/kwin_window_backend.h"
#include "infrastructure/process_launcher.h"
#include "infrastructure/workspace_repository.h"
#include "presentation/workspace_list_model.h"

#include <KIconTheme>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QApplication>
#include <QDir>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>

int main(int argc, char* argv[])
{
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

    const QString dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString databasePath = QDir(dataDirectory).filePath(QStringLiteral("linux-context.sqlite3"));

    WorkspaceRepository repository(databasePath);
    QString initializationError;
    if (!repository.initialize(&initializationError)) {
        qCritical().noquote() << "Falha ao inicializar a base de dados:" << initializationError;
        return 1;
    }

    WorkspaceListModel workspaceModel(&repository);
    ProcessLauncher launcher;
    KWinWindowBackend windowBackend;
    ActivationService activationService(&repository, &launcher, &windowBackend);
    activationService.refreshBackendStatus();

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.rootContext()->setContextProperty(QStringLiteral("workspaceModel"), &workspaceModel);
    engine.rootContext()->setContextProperty(QStringLiteral("activationService"),
                                             &activationService);
    engine.loadFromModule(QStringLiteral("org.linuxcontext.app"), QStringLiteral("Main"));

    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Não foi possível carregar a interface QML.";
        return 1;
    }

    return app.exec();
}
