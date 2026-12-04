#pragma once

#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <optional>

enum class TriggerKind { Manual, SessionStart, FileAppeared, Timer };

enum class AutomationPermission { Launch, OpenUrl, SetDesktop };

inline constexpr int kMaxAutomationDelayMs = 5 * 60 * 1000;
inline constexpr int kMinAutomationIntervalMs = 60 * 1000;
inline constexpr int kMaxAutomationIntervalMs = 24 * 60 * 60 * 1000;

inline QString automationPermissionName(AutomationPermission permission) {
    switch (permission) {
    case AutomationPermission::Launch:
        return QStringLiteral("launch");
    case AutomationPermission::OpenUrl:
        return QStringLiteral("openUrl");
    case AutomationPermission::SetDesktop:
        return QStringLiteral("setDesktop");
    }
    return {};
}

inline std::optional<AutomationPermission> automationPermissionFromName(const QString& name) {
    if (name == QStringLiteral("launch")) {
        return AutomationPermission::Launch;
    }
    if (name == QStringLiteral("openUrl")) {
        return AutomationPermission::OpenUrl;
    }
    if (name == QStringLiteral("setDesktop")) {
        return AutomationPermission::SetDesktop;
    }
    return std::nullopt;
}

struct AutomationAction final {
    QString id;
    QString type;
    QString target;
    int delayMs = 0;
    QList<QString> conditions;
    QStringList requiredPermissions;
    bool confirmBeforeRun = false;
};

struct AutomationRun final {
    QString id;
    QDateTime startedAt;
    QDateTime finishedAt;
    QString status;
    QStringList log;
    // Empty in drafts and records created before migration 7.
    QString sourceWorkspaceId;
    QString sourceAutomationId;
};

Q_DECLARE_METATYPE(AutomationRun)
