#include "settings.h"

#include "infrastructure/file_permissions.h"

#include <KConfig>
#include <KConfigGroup>
#include <QKeySequence>
#include <QLatin1StringView>

namespace {

constexpr QLatin1StringView kGroup("General");
constexpr QLatin1StringView kThemeKey("theme");
constexpr QLatin1StringView kDensityKey("density");
constexpr QLatin1StringView kViewModeKey("viewMode");
constexpr QLatin1StringView kConfirmKey("confirmBeforeActivate");
constexpr QLatin1StringView kShortcutKey("shortcut");

QString normalizedShortcut(const QString& shortcut) {
    if (shortcut.isEmpty()) {
        return {};
    }
    if (shortcut.contains(QLatin1Char(','))) {
        return {};
    }
    const QKeySequence sequence = QKeySequence::fromString(shortcut, QKeySequence::PortableText);
    return sequence.isEmpty() ? QString() : sequence.toString(QKeySequence::PortableText);
}

QString toString(Settings::Theme theme) {
    switch (theme) {
    case Settings::Theme::Light:
        return QStringLiteral("Light");
    case Settings::Theme::Dark:
        return QStringLiteral("Dark");
    case Settings::Theme::System:
        break;
    }
    return QStringLiteral("System");
}

QString toString(Settings::Density density) {
    return density == Settings::Density::Compact ? QStringLiteral("Compact")
                                                 : QStringLiteral("Comfortable");
}

QString toString(Settings::ViewMode viewMode) {
    return viewMode == Settings::ViewMode::Grid ? QStringLiteral("Grid") : QStringLiteral("List");
}

} // namespace

Settings::Settings(KConfig* config, QObject* parent) : QObject(parent), m_config(config) {}

KConfigGroup Settings::group() const {
    return KConfigGroup(m_config, QString(kGroup));
}

void Settings::persist(QLatin1StringView key, const QString& value) {
    group().writeEntry(key, value);
    m_config->sync();
    FilePermissions::restrictToOwner(
        FilePermissions::configFilePath(m_config->name(), m_config->locationType()));
    Q_EMIT changed();
}

Settings::Theme Settings::theme() const {
    const QString value = group().readEntry(kThemeKey, QStringLiteral("System"));
    if (value == QLatin1String("Light")) {
        return Theme::Light;
    }
    if (value == QLatin1String("Dark")) {
        return Theme::Dark;
    }
    return Theme::System;
}

Settings::Density Settings::density() const {
    const QString value = group().readEntry(kDensityKey, QStringLiteral("Comfortable"));
    return value == QLatin1String("Compact") ? Density::Compact : Density::Comfortable;
}

Settings::ViewMode Settings::viewMode() const {
    const QString value = group().readEntry(kViewModeKey, QStringLiteral("List"));
    return value == QLatin1String("Grid") ? ViewMode::Grid : ViewMode::List;
}

bool Settings::confirmBeforeActivate() const {
    const QString value = group().readEntry(kConfirmKey, QStringLiteral("true"));
    if (value == QLatin1String("false")) {
        return false;
    }
    return true;
}

QString Settings::shortcut() const {
    return normalizedShortcut(group().readEntry(kShortcutKey, QString()));
}

void Settings::setTheme(Theme theme) {
    if (theme != this->theme()) {
        persist(kThemeKey, toString(theme));
    }
}

void Settings::setDensity(Density density) {
    if (density != this->density()) {
        persist(kDensityKey, toString(density));
    }
}

void Settings::setViewMode(ViewMode viewMode) {
    if (viewMode != this->viewMode()) {
        persist(kViewModeKey, toString(viewMode));
    }
}

void Settings::setConfirmBeforeActivate(bool confirmBeforeActivate) {
    if (confirmBeforeActivate != this->confirmBeforeActivate()) {
        persist(kConfirmKey,
                confirmBeforeActivate ? QStringLiteral("true") : QStringLiteral("false"));
    }
}

bool Settings::setShortcut(const QString& shortcut) {
    const QString candidate = shortcut.trimmed();
    const QString canonical = normalizedShortcut(candidate);
    const auto comparable = [](const QString& value) {
        QString cleaned = value;
        cleaned.remove(QLatin1Char(' '));
        return cleaned.toLower();
    };
    if (comparable(canonical) != comparable(candidate)) {
        return false;
    }
    if (canonical != this->shortcut()) {
        persist(kShortcutKey, canonical);
    }
    return true;
}
