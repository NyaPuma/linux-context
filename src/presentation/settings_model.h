#pragma once

#include "infrastructure/settings.h"

#include <QColor>
#include <QObject>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QVariantList>

class GlobalShortcutManager;

class SettingsModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme NOTIFY settingsChanged)
    Q_PROPERTY(QString density READ density NOTIFY settingsChanged)
    Q_PROPERTY(QString viewMode READ viewMode NOTIFY settingsChanged)
    Q_PROPERTY(bool confirmBeforeActivate READ confirmBeforeActivate NOTIFY settingsChanged)
    Q_PROPERTY(QString shortcut READ shortcut NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList globalShortcutContexts READ globalShortcutContexts NOTIFY
                   globalShortcutContextsChanged)
    Q_PROPERTY(
        QString globalShortcutError READ globalShortcutError NOTIFY globalShortcutErrorChanged)
    Q_PROPERTY(QStringList themes READ themes CONSTANT)
    Q_PROPERTY(QStringList densities READ densities CONSTANT)
    Q_PROPERTY(QStringList viewModes READ viewModes CONSTANT)
    Q_PROPERTY(QColor textColor READ textColor NOTIFY settingsChanged)
    Q_PROPERTY(QColor disabledTextColor READ disabledTextColor NOTIFY settingsChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor NOTIFY settingsChanged)
    Q_PROPERTY(QColor highlightColor READ highlightColor NOTIFY settingsChanged)
    Q_PROPERTY(QColor highlightedTextColor READ highlightedTextColor NOTIFY settingsChanged)
    Q_PROPERTY(QColor negativeTextColor READ negativeTextColor NOTIFY settingsChanged)
    Q_PROPERTY(QColor positiveTextColor READ positiveTextColor NOTIFY settingsChanged)

  public:
    explicit SettingsModel(Settings* settings, GlobalShortcutManager* globalShortcuts = nullptr,
                           QObject* parent = nullptr);

    [[nodiscard]] QString theme() const;
    [[nodiscard]] QString density() const;
    [[nodiscard]] QString viewMode() const;
    [[nodiscard]] bool confirmBeforeActivate() const;
    [[nodiscard]] QString shortcut() const;
    [[nodiscard]] QVariantList globalShortcutContexts() const;
    [[nodiscard]] QString globalShortcutError() const;
    [[nodiscard]] QStringList themes() const;
    [[nodiscard]] QStringList densities() const;
    [[nodiscard]] QStringList viewModes() const;

    [[nodiscard]] QColor textColor() const;
    [[nodiscard]] QColor disabledTextColor() const;
    [[nodiscard]] QColor backgroundColor() const;
    [[nodiscard]] QColor highlightColor() const;
    [[nodiscard]] QColor highlightedTextColor() const;
    [[nodiscard]] QColor negativeTextColor() const;
    [[nodiscard]] QColor positiveTextColor() const;

    [[nodiscard]] QPalette applicationPalette() const;

    Q_INVOKABLE void setTheme(const QString& theme);
    Q_INVOKABLE void setDensity(const QString& density);
    Q_INVOKABLE void setViewMode(const QString& viewMode);
    Q_INVOKABLE void setConfirmBeforeActivate(bool confirmBeforeActivate);
    Q_INVOKABLE bool setShortcut(const QString& shortcut);
    Q_INVOKABLE bool setGlobalShortcut(const QString& workspaceId, const QString& sequence);
    Q_INVOKABLE bool clearGlobalShortcut(const QString& workspaceId);

  Q_SIGNALS:
    void settingsChanged();
    void globalShortcutContextsChanged();
    void globalShortcutErrorChanged();

  private:
    Settings* m_settings = nullptr;
    GlobalShortcutManager* m_globalShortcuts = nullptr;
    // Captured before any setPalette() so System can restore the real desktop palette.
    QPalette m_systemPalette;
};
