#pragma once

#include <QString>
#include <optional>

enum class AutomationVariableKind { Text, Number, Path };

inline QString automationVariableKindName(AutomationVariableKind kind) {
    switch (kind) {
    case AutomationVariableKind::Text:
        return QStringLiteral("Text");
    case AutomationVariableKind::Number:
        return QStringLiteral("Number");
    case AutomationVariableKind::Path:
        return QStringLiteral("Path");
    }
    return {};
}

inline std::optional<AutomationVariableKind> automationVariableKindFromName(const QString& name) {
    if (name == QStringLiteral("Text")) {
        return AutomationVariableKind::Text;
    }
    if (name == QStringLiteral("Number")) {
        return AutomationVariableKind::Number;
    }
    if (name == QStringLiteral("Path")) {
        return AutomationVariableKind::Path;
    }
    return std::nullopt;
}

struct AutomationVariable final {
    QString id;
    QString name;
    AutomationVariableKind kind = AutomationVariableKind::Text;
    QString value;
};
