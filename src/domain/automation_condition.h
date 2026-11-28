#pragma once

#include <QString>
#include <optional>

enum class AutomationConditionOp { Equals, NotEquals, IsSet, IsUnset };

inline QString automationConditionOpName(AutomationConditionOp op) {
    switch (op) {
    case AutomationConditionOp::Equals:
        return QStringLiteral("Equals");
    case AutomationConditionOp::NotEquals:
        return QStringLiteral("NotEquals");
    case AutomationConditionOp::IsSet:
        return QStringLiteral("IsSet");
    case AutomationConditionOp::IsUnset:
        return QStringLiteral("IsUnset");
    }
    return {};
}

inline std::optional<AutomationConditionOp> automationConditionOpFromName(const QString& name) {
    if (name == QStringLiteral("Equals")) {
        return AutomationConditionOp::Equals;
    }
    if (name == QStringLiteral("NotEquals")) {
        return AutomationConditionOp::NotEquals;
    }
    if (name == QStringLiteral("IsSet")) {
        return AutomationConditionOp::IsSet;
    }
    if (name == QStringLiteral("IsUnset")) {
        return AutomationConditionOp::IsUnset;
    }
    return std::nullopt;
}

struct AutomationCondition final {
    QString id;
    QString automationId;
    QString variableName;
    AutomationConditionOp op = AutomationConditionOp::Equals;
    QString value;
};
