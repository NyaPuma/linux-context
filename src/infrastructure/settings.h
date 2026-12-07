#pragma once

#include <QLatin1StringView>
#include <QObject>
#include <QString>

class KConfig;
class KConfigGroup;

class Settings final : public QObject {
    Q_OBJECT

  public:
    enum class Theme { System, Light, Dark };
    Q_ENUM(Theme)

    enum class Density { Compact, Comfortable };
    Q_ENUM(Density)

    enum class ViewMode { List, Grid };
    Q_ENUM(ViewMode)

    explicit Settings(KConfig* config, QObject* parent = nullptr);

    [[nodiscard]] Theme theme() const;
    [[nodiscard]] Density density() const;
    [[nodiscard]] ViewMode viewMode() const;
    [[nodiscard]] bool confirmBeforeActivate() const;
    [[nodiscard]] QString shortcut() const;

    void setTheme(Theme theme);
    void setDensity(Density density);
    void setViewMode(ViewMode viewMode);
    void setConfirmBeforeActivate(bool confirmBeforeActivate);
    bool setShortcut(const QString& shortcut);

  Q_SIGNALS:
    void changed();

  private:
    [[nodiscard]] KConfigGroup group() const;
    void persist(QLatin1StringView key, const QString& value);

    KConfig* m_config = nullptr;
};
