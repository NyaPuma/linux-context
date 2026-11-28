#pragma once

#include "automation_action.h"
#include "automation_condition.h"
#include "automation_variable.h"

#include <QList>
#include <QString>
#include <QStringList>

struct Automation final {
    QString id;
    QString workspaceId;
    QString name;
    QString trigger;
    bool enabled = true;
    QList<AutomationAction> actions;
    QList<AutomationVariable> variables;
    QList<AutomationCondition> conditions;
    QStringList grantedPermissions;
    // 0 = automação legada (comportamento anterior); 1 = lista explícita e fail-closed.
    int permissionsVersion = 1;
    QString triggerPath;
    int triggerIntervalMs = 0;
    bool consentGiven = false;
    quint64 consentRevision = 0;
    qint64 consentRevisionAtGrant = -1;
};
