#pragma once

#include "automation_action.h"

#include <QList>
#include <QString>

struct Automation final {
    QString id;
    QString workspaceId;
    QString name;
    QString trigger;
    bool enabled = true;
    QList<AutomationAction> actions;
};
