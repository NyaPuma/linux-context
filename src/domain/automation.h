#pragma once

#include <QList>
#include <QString>

struct AutomationAction final {
    QString id;
    QString type;
};

struct Automation final {
    QString id;
    QString workspaceId;
    QString name;
    QString trigger;
    bool enabled = true;
    QList<AutomationAction> actions;
};
