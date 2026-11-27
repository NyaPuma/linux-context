#include "infrastructure/settings.h"
#include "presentation/settings_model.h"

#include <KConfig>
#include <KConfigGroup>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPalette>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class SettingsTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void defaultsAreSafe();
    void valuesPersistAcrossInstances();
    void invalidStoredValuesFallBackToDefaults();
    void modelExposesPropertiesAndInvokables();
    void shortcutIsValidated();
    void systemThemeRestoresCapturedPalette();
    void configFilesArePrivateAfterSync();
};

void SettingsTest::defaultsAreSafe() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    KConfig config(temporaryDirectory.filePath(QStringLiteral("settings.rc")),
                   KConfig::SimpleConfig);
    Settings settings(&config);

    QCOMPARE(settings.theme(), Settings::Theme::System);
    QCOMPARE(settings.density(), Settings::Density::Comfortable);
    QCOMPARE(settings.viewMode(), Settings::ViewMode::List);
    QVERIFY(settings.confirmBeforeActivate());
    QVERIFY(settings.shortcut().isEmpty());
}

void SettingsTest::valuesPersistAcrossInstances() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("settings.rc"));

    KConfig config(path, KConfig::SimpleConfig);
    Settings settings(&config);
    QSignalSpy changedSpy(&settings, &Settings::changed);

    settings.setTheme(Settings::Theme::Dark);
    settings.setDensity(Settings::Density::Compact);
    settings.setViewMode(Settings::ViewMode::Grid);
    settings.setConfirmBeforeActivate(false);
    QVERIFY(settings.setShortcut(QStringLiteral("Ctrl+Alt+L")));
    QCOMPARE(changedSpy.count(), 5);

    KConfig reloaded(path, KConfig::SimpleConfig);
    Settings restored(&reloaded);
    QCOMPARE(restored.theme(), Settings::Theme::Dark);
    QCOMPARE(restored.density(), Settings::Density::Compact);
    QCOMPARE(restored.viewMode(), Settings::ViewMode::Grid);
    QVERIFY(!restored.confirmBeforeActivate());
    QCOMPARE(restored.shortcut(), QStringLiteral("Ctrl+Alt+L"));
}

void SettingsTest::invalidStoredValuesFallBackToDefaults() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    KConfig config(temporaryDirectory.filePath(QStringLiteral("settings.rc")),
                   KConfig::SimpleConfig);
    KConfigGroup group(&config, QStringLiteral("General"));
    group.writeEntry(QStringLiteral("theme"), QStringLiteral("Neon"));
    group.writeEntry(QStringLiteral("density"), QStringLiteral("sparse"));
    group.writeEntry(QStringLiteral("viewMode"), QStringLiteral("Tiles"));
    group.writeEntry(QStringLiteral("confirmBeforeActivate"), QStringLiteral("maybe"));
    config.sync();

    Settings settings(&config);
    QCOMPARE(settings.theme(), Settings::Theme::System);
    QCOMPARE(settings.density(), Settings::Density::Comfortable);
    QCOMPARE(settings.viewMode(), Settings::ViewMode::List);
    QVERIFY(settings.confirmBeforeActivate());
}

void SettingsTest::modelExposesPropertiesAndInvokables() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    KConfig config(temporaryDirectory.filePath(QStringLiteral("settings.rc")),
                   KConfig::SimpleConfig);
    Settings settings(&config);
    SettingsModel model(&settings);
    QSignalSpy changedSpy(&model, &SettingsModel::settingsChanged);

    QCOMPARE(model.theme(), QStringLiteral("System"));
    QCOMPARE(model.density(), QStringLiteral("Comfortable"));
    QCOMPARE(model.viewMode(), QStringLiteral("List"));
    QVERIFY(model.confirmBeforeActivate());
    QVERIFY(model.shortcut().isEmpty());
    QCOMPARE(model.themes(), QStringList({QStringLiteral("System"), QStringLiteral("Light"),
                                          QStringLiteral("Dark")}));
    QCOMPARE(model.viewModes(), QStringList({QStringLiteral("List"), QStringLiteral("Grid")}));

    QVERIFY(QMetaObject::invokeMethod(&model, "setTheme", Q_ARG(QString, QStringLiteral("Light"))));
    QVERIFY(
        QMetaObject::invokeMethod(&model, "setDensity", Q_ARG(QString, QStringLiteral("Compact"))));
    QVERIFY(
        QMetaObject::invokeMethod(&model, "setViewMode", Q_ARG(QString, QStringLiteral("Grid"))));
    QVERIFY(QMetaObject::invokeMethod(&model, "setConfirmBeforeActivate", Q_ARG(bool, false)));
    QCOMPARE(changedSpy.count(), 4);

    QCOMPARE(model.theme(), QStringLiteral("Light"));
    QCOMPARE(model.density(), QStringLiteral("Compact"));
    QCOMPARE(model.viewMode(), QStringLiteral("Grid"));
    QVERIFY(!model.confirmBeforeActivate());
    QCOMPARE(settings.theme(), Settings::Theme::Light);
    QCOMPARE(settings.viewMode(), Settings::ViewMode::Grid);

    model.setTheme(QStringLiteral("Neon"));
    QCOMPARE(model.theme(), QStringLiteral("Light"));
    QCOMPARE(changedSpy.count(), 4);
}

void SettingsTest::shortcutIsValidated() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    KConfig config(temporaryDirectory.filePath(QStringLiteral("settings.rc")),
                   KConfig::SimpleConfig);
    Settings settings(&config);
    SettingsModel model(&settings);

    QVERIFY(!model.setShortcut(QStringLiteral("Ctrl+Alt+NotAKey")));
    QVERIFY(model.shortcut().isEmpty());

    QVERIFY(model.setShortcut(QStringLiteral("ctrl+alt+l")));
    QCOMPARE(model.shortcut(), QStringLiteral("Ctrl+Alt+L"));

    QVERIFY(model.setShortcut(QString()));
    QVERIFY(model.shortcut().isEmpty());
}

void SettingsTest::systemThemeRestoresCapturedPalette() {
    const QPalette originalPalette = QGuiApplication::palette();
    const QColor distinctiveColor(1, 2, 3);
    QPalette systemPalette = originalPalette;
    systemPalette.setColor(QPalette::Window, distinctiveColor);
    QGuiApplication::setPalette(systemPalette);

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    KConfig config(temporaryDirectory.filePath(QStringLiteral("settings.rc")),
                   KConfig::SimpleConfig);
    Settings settings(&config);
    SettingsModel model(&settings); // captures the current (system) palette

    model.setTheme(QStringLiteral("Dark"));
    QGuiApplication::setPalette(model.applicationPalette()); // as main.cpp does on change
    const QColor darkWindow = QGuiApplication::palette().color(QPalette::Window);

    model.setTheme(QStringLiteral("System"));
    QGuiApplication::setPalette(model.applicationPalette());
    const QColor restoredWindow = QGuiApplication::palette().color(QPalette::Window);

    QGuiApplication::setPalette(originalPalette);

    QVERIFY(darkWindow != distinctiveColor);
    QCOMPARE(restoredWindow, distinctiveColor);
}

void SettingsTest::configFilesArePrivateAfterSync() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QFile::Permissions ownerOnly =
        QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser;

    const QString absolutePath = temporaryDirectory.filePath(QStringLiteral("settings.rc"));
    KConfig config(absolutePath, KConfig::SimpleConfig);
    Settings settings(&config);
    settings.setTheme(Settings::Theme::Dark);
    QVERIFY(QFileInfo::exists(absolutePath));
    QCOMPARE(QFileInfo(absolutePath).permissions(), ownerOnly);

    // O agente usa um nome relativo resolvido por QStandardPaths; cobrimos também esse caso.
    const QByteArray oldConfigHome = qgetenv("XDG_CONFIG_HOME");
    const auto restoreConfigHome =
        qScopeGuard([oldConfigHome] { qputenv("XDG_CONFIG_HOME", oldConfigHome); });
    qputenv("XDG_CONFIG_HOME", temporaryDirectory.path().toUtf8());
    KConfig named(QStringLiteral("linuxcontextrc"), KConfig::SimpleConfig);
    Settings namedSettings(&named);
    namedSettings.setDensity(Settings::Density::Compact);
    const QString resolved =
        QDir(temporaryDirectory.path()).filePath(QStringLiteral("linuxcontextrc"));
    QVERIFY(QFileInfo::exists(resolved));
    QCOMPARE(QFileInfo(resolved).permissions(), ownerOnly);
}

QTEST_MAIN(SettingsTest)

#include "tst_settings.moc"
