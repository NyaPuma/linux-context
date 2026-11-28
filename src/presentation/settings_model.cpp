#include "settings_model.h"

#include "application/global_shortcut_manager.h"

#include <KColorScheme>
#include <KConfig>
#include <KSharedConfig>
#include <QGuiApplication>
#include <QStandardPaths>

namespace {

KSharedConfigPtr schemeConfig(Settings::Theme theme) {
    QString schemeFile;
    switch (theme) {
    case Settings::Theme::Light:
        schemeFile = QStringLiteral("color-schemes/BreezeLight.colors");
        break;
    case Settings::Theme::Dark:
        schemeFile = QStringLiteral("color-schemes/BreezeDark.colors");
        break;
    case Settings::Theme::System:
        return {};
    }
    const QString path = QStandardPaths::locate(QStandardPaths::GenericDataLocation, schemeFile);
    return path.isEmpty() ? KSharedConfigPtr()
                          : KSharedConfig::openConfig(path, KConfig::SimpleConfig);
}

QColor foregroundColor(Settings::Theme theme, KColorScheme::ColorSet colorSet,
                       KColorScheme::ForegroundRole role) {
    return KColorScheme(QPalette::Active, colorSet, schemeConfig(theme)).foreground(role).color();
}

QColor schemeBackgroundColor(Settings::Theme theme, KColorScheme::ColorSet colorSet,
                             KColorScheme::BackgroundRole role) {
    return KColorScheme(QPalette::Active, colorSet, schemeConfig(theme)).background(role).color();
}

} // namespace

SettingsModel::SettingsModel(Settings* settings, GlobalShortcutManager* globalShortcuts,
                             QObject* parent)
    : QObject(parent), m_settings(settings), m_globalShortcuts(globalShortcuts),
      m_systemPalette(QGuiApplication::palette()) {
    connect(settings, &Settings::changed, this, &SettingsModel::settingsChanged);
    if (m_globalShortcuts != nullptr) {
        connect(m_globalShortcuts, &GlobalShortcutManager::contextsChanged, this,
                &SettingsModel::globalShortcutContextsChanged);
        connect(m_globalShortcuts, &GlobalShortcutManager::errorMessageChanged, this,
                &SettingsModel::globalShortcutErrorChanged);
    }
}

QString SettingsModel::theme() const {
    switch (m_settings->theme()) {
    case Settings::Theme::Light:
        return QStringLiteral("Light");
    case Settings::Theme::Dark:
        return QStringLiteral("Dark");
    case Settings::Theme::System:
        return QStringLiteral("System");
    }
    return QStringLiteral("System");
}

QString SettingsModel::density() const {
    return m_settings->density() == Settings::Density::Compact ? QStringLiteral("Compact")
                                                               : QStringLiteral("Comfortable");
}

QString SettingsModel::viewMode() const {
    return m_settings->viewMode() == Settings::ViewMode::Grid ? QStringLiteral("Grid")
                                                              : QStringLiteral("List");
}

bool SettingsModel::confirmBeforeActivate() const {
    return m_settings->confirmBeforeActivate();
}

QString SettingsModel::shortcut() const {
    return m_settings->shortcut();
}

QVariantList SettingsModel::globalShortcutContexts() const {
    return m_globalShortcuts != nullptr ? m_globalShortcuts->contexts() : QVariantList();
}

QString SettingsModel::globalShortcutError() const {
    return m_globalShortcuts != nullptr ? m_globalShortcuts->errorMessage() : QString();
}

QStringList SettingsModel::themes() const {
    return {QStringLiteral("System"), QStringLiteral("Light"), QStringLiteral("Dark")};
}

QStringList SettingsModel::densities() const {
    return {QStringLiteral("Comfortable"), QStringLiteral("Compact")};
}

QStringList SettingsModel::viewModes() const {
    return {QStringLiteral("List"), QStringLiteral("Grid")};
}

QColor SettingsModel::textColor() const {
    return foregroundColor(m_settings->theme(), KColorScheme::View, KColorScheme::NormalText);
}

QColor SettingsModel::disabledTextColor() const {
    return foregroundColor(m_settings->theme(), KColorScheme::View, KColorScheme::InactiveText);
}

QColor SettingsModel::backgroundColor() const {
    return schemeBackgroundColor(m_settings->theme(), KColorScheme::View,
                                 KColorScheme::NormalBackground);
}

QColor SettingsModel::highlightColor() const {
    return schemeBackgroundColor(m_settings->theme(), KColorScheme::Selection,
                                 KColorScheme::NormalBackground);
}

QColor SettingsModel::highlightedTextColor() const {
    return foregroundColor(m_settings->theme(), KColorScheme::Selection, KColorScheme::NormalText);
}

QColor SettingsModel::negativeTextColor() const {
    return foregroundColor(m_settings->theme(), KColorScheme::View, KColorScheme::NegativeText);
}

QColor SettingsModel::positiveTextColor() const {
    return foregroundColor(m_settings->theme(), KColorScheme::View, KColorScheme::PositiveText);
}

QPalette SettingsModel::applicationPalette() const {
    if (m_settings->theme() == Settings::Theme::System) {
        return m_systemPalette;
    }
    return KColorScheme::createApplicationPalette(schemeConfig(m_settings->theme()));
}

void SettingsModel::setTheme(const QString& theme) {
    if (theme == QLatin1String("System")) {
        m_settings->setTheme(Settings::Theme::System);
    } else if (theme == QLatin1String("Light")) {
        m_settings->setTheme(Settings::Theme::Light);
    } else if (theme == QLatin1String("Dark")) {
        m_settings->setTheme(Settings::Theme::Dark);
    }
}

void SettingsModel::setDensity(const QString& density) {
    if (density == QLatin1String("Compact")) {
        m_settings->setDensity(Settings::Density::Compact);
    } else if (density == QLatin1String("Comfortable")) {
        m_settings->setDensity(Settings::Density::Comfortable);
    }
}

void SettingsModel::setViewMode(const QString& viewMode) {
    if (viewMode == QLatin1String("Grid")) {
        m_settings->setViewMode(Settings::ViewMode::Grid);
    } else if (viewMode == QLatin1String("List")) {
        m_settings->setViewMode(Settings::ViewMode::List);
    }
}

void SettingsModel::setConfirmBeforeActivate(bool confirmBeforeActivate) {
    m_settings->setConfirmBeforeActivate(confirmBeforeActivate);
}

bool SettingsModel::setShortcut(const QString& shortcut) {
    return m_settings->setShortcut(shortcut);
}

bool SettingsModel::setGlobalShortcut(const QString& workspaceId, const QString& sequence) {
    return m_globalShortcuts != nullptr && m_globalShortcuts->setShortcut(workspaceId, sequence);
}

bool SettingsModel::clearGlobalShortcut(const QString& workspaceId) {
    return m_globalShortcuts != nullptr && m_globalShortcuts->clearShortcut(workspaceId);
}
